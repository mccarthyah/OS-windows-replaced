/* 32-bit x86 interpreter for running PE32 apps safely inside the kernel.
 *
 * The app image is loaded at its preferred base (0x02000000); the interpreter
 * uses the real memory of the running kernel (flat address space): app code
 * and data are plain pointers.  Registers live in a struct, except ESP/EBP
 * which are emulated in the struct as well (app stack = real kernel heap).
 * Calls into the Win32 API go through a small stub page of `int 0x30` style
 * traps: the interpreter detects EIP inside the API trampoline range and
 * calls the native implementation directly.
 */
#include "types.h"
#include "pe.h"
#include "gui.h"
#include "serial.h"
#include "thread.h"

struct vmctx *vm_current = 0;

/* ---- x86 registers in the interpreter ---- */
enum { EAX=0, ECX, EDX, EBX, ESP, EBP, ESI, EDI };
#define FL_CF 0x001
#define FL_ZF 0x040
#define FL_SF 0x080
#define FL_OF 0x800
#define FL_DF 0x400

extern const struct { const char *dll; const char *name; void *fn; } winapi_exports[];
extern const int winapi_export_count;
extern u32 win32_find_export(const char *name);

/* API ranges: the PE's IAT points at real kernel function addresses; the
 * interpreter checks whether EIP is one of the exported win32_* functions. */
static int api_index_at(u32 addr)
{
    for (int i = 0; i < winapi_export_count; i++)
        if ((u32)winapi_exports[i].fn == addr) return i;
    return -1;
}

extern void *heap_alloc(size_t size);
extern int msg_peek(wmsg_t *out, u32 hwnd, u32 min, u32 max, int remove);
extern u32 get_tick_count(void);
extern int fs_open(const char *path, u8 **data, u32 *size);
static inline u32 rd32(u32 a) { return *(u32*)a; }
/* Win32 exports are stdcall: the callee pops its own arguments.  We must call
 * each one through a typedef with the *matching* arity, otherwise the host
 * stack is unbalanced (the callee pops fewer bytes than the caller reserved). */
#define STD(n) __attribute__((stdcall))
typedef u32 (STD(0) *fn0)(void);
typedef u32 (STD(1) *fn1)(u32);
typedef u32 (STD(2) *fn2)(u32,u32);
typedef u32 (STD(3) *fn3)(u32,u32,u32);
typedef u32 (STD(4) *fn4)(u32,u32,u32,u32);
typedef u32 (STD(5) *fn5)(u32,u32,u32,u32,u32);
typedef u32 (STD(6) *fn6)(u32,u32,u32,u32,u32,u32);
typedef u32 (STD(7) *fn7)(u32,u32,u32,u32,u32,u32,u32);
typedef u32 (STD(8) *fn8)(u32,u32,u32,u32,u32,u32,u32,u32);
typedef u32 (STD(9) *fn9)(u32,u32,u32,u32,u32,u32,u32,u32,u32);
typedef u32 (STD(10) *fn10)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32);
typedef u32 (STD(11) *fn11)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32);
typedef u32 (STD(12) *fn12)(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32);
static u32 call_api(int idx, u32 *args, int nargs)
{
    void *p = winapi_exports[idx].fn;
    u32 a[12];
    for (int i = 0; i < 12; i++) a[i] = i < nargs ? args[i] : 0;
    switch (nargs) {
    case 0: return ((fn0)p)();
    case 1: return ((fn1)p)(a[0]);
    case 2: return ((fn2)p)(a[0], a[1]);
    case 3: return ((fn3)p)(a[0], a[1], a[2]);
    case 4: return ((fn4)p)(a[0], a[1], a[2], a[3]);
    case 5: return ((fn5)p)(a[0], a[1], a[2], a[3], a[4]);
    case 6: return ((fn6)p)(a[0], a[1], a[2], a[3], a[4], a[5]);
    case 7: return ((fn7)p)(a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    case 8: return ((fn8)p)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    case 9: return ((fn9)p)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8]);
    case 10: return ((fn10)p)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]);
    case 11: return ((fn11)p)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10]);
    case 12: return ((fn12)p)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11]);
    default: return 0;
    }
}
#define APP_BASE 0x02000000u
#define APP_IMAGE_MAX 0x00800000u   /* 8 MB reserved for the loaded app image */

/* ---- per-app state ---- */
static int app_running = 0;
static struct vmctx g_vm;
static u32 g_app_base = APP_BASE;   /* ELF link base 0x02001000 -> virtual base is 0x02000000 */
static u32 g_app_heap_limit;
static u32 g_entry_rva;
void set_pe_entry(u32 rva) { g_entry_rva = rva; }
u32 pe_entry_rva(void) { return g_entry_rva; }

/* ---- one instruction ---- */
#include "interp_ops.h"

/* ---- run until exit / max steps ---- */
static void vm_run(struct vmctx *vm, int max_steps)
{
    int steps = 0;
    g_vm = *vm;
    while (g_vm.running) {
        u32 eip = g_vm.eip;
        int idx = api_index_at(eip);
        if (idx >= 0) {
            extern u32 winapi_nargs_export(int idx);
            int na = winapi_nargs_export(idx);
            u32 args[12];
            u32 sp = g_vm.reg[R_ESP];
            for (int i = 0; i < na && i < 12; i++) args[i] = m32(sp + 4 + i * 4);
            /* blocking APIs: yield the slice (EIP stays on the API call) */
            const char *fn = winapi_exports[idx].name;
            if (!strcmp(fn, "GetMessageA")) {
                wmsg_t probe;
                if (!msg_peek(&probe, args[1], args[2], args[3], 0)) {
                    g_vm.blocked = 1;
                    break;
                }
            } else if (!strcmp(fn, "Sleep")) {
                u32 ms = args[0];
                if (ms > 0) {
                    if (!g_vm.wake_tick) g_vm.wake_tick = get_tick_count() + (ms + 9) / 10;
                    if ((s32)(g_vm.wake_tick - get_tick_count()) > 0) {
                        g_vm.blocked = 1;
                        break;
                    }
                    g_vm.wake_tick = 0;
                }
            }
            g_vm.blocked = 0;
            u32 ret = call_api(idx, args, na);
            g_vm.reg[R_ESP] = sp + 4 + na * 4;
            g_vm.reg[R_EAX] = ret;
            g_vm.eip = m32(sp);
            if (!g_vm.running) break;
            continue;
        }
        if (eip == 0 || eip == 0xFFFFFFFF) { g_vm.running = 0; break; }
        step_instruction(&g_vm);
        if (++steps >= max_steps) break;
    }
    *vm = g_vm;
}

/* ---- nested call into app code (window procedures) ----
 *
 * The GUI layer needs to call back into the app (e.g. WM_PAINT -> wndproc).
 * Because the app is not native code, we must run the interpreter.  The outer
 * vm_run() frame is suspended in g_vm while the nested call runs on a saved
 * copy, and a sentinel return address stops the nested run when the app
 * function returns. */
#define PROC_SENTINEL 0x0FFFFFF0u

static int vm_call_nested(u32 proc, u32 hwnd, u32 msg, u32 wp, u32 lp, u32 *out)
{
    if (!app_running || !proc) return 0;
    struct vmctx saved = g_vm;
    u32 sp = (g_vm.reg[R_ESP] - 4 * 5) & ~3u;
    /* callee sees [esp]=return address, [esp+4]=arg0, [esp+8]=arg1, ... */
    w32(sp + 0, PROC_SENTINEL);
    w32(sp + 4, hwnd);
    w32(sp + 8, msg);
    w32(sp + 12, wp);
    w32(sp + 16, lp);
    g_vm.reg[R_ESP] = sp;
    g_vm.eip = proc;
    g_vm.blocked = 0;
    int steps = 0;
    while (g_vm.running) {
        if (g_vm.eip == PROC_SENTINEL) break;
        u32 eip = g_vm.eip;
        int idx = api_index_at(eip);
        if (idx >= 0) {
            extern u32 winapi_nargs_export(int idx);
            int na = winapi_nargs_export(idx);
            u32 args[12];
            u32 csp = g_vm.reg[R_ESP];
            for (int i = 0; i < na && i < 12; i++) args[i] = m32(csp + 4 + i * 4);
            const char *fn = winapi_exports[idx].name;
            if (!strcmp(fn, "GetMessageA")) { g_vm.blocked = 1; break; }
            u32 ret = call_api(idx, args, na);
            g_vm.reg[R_ESP] = csp + 4 + na * 4;
            g_vm.reg[R_EAX] = ret;
            g_vm.eip = m32(csp);
            if (!g_vm.running) break;
            continue;
        }
        if (eip == 0 || eip == 0xFFFFFFFF) { g_vm.running = 0; break; }
        step_instruction(&g_vm);
        if (++steps >= 2000000) break;
    }
    u32 ret = g_vm.reg[R_EAX];
    int was_blocked = g_vm.blocked;
    g_vm = saved;
    if (was_blocked) g_vm.blocked = 1;
    if (out) *out = ret;
    return 1;
}

void pe_app_exit(u32 code)
{
    if (vm_current) { vm_current->running = 0; vm_current->exit_code = (int)code; }
}

/* ---- run the app in slices from the kernel main loop ---- */

int pe_active(void) { return app_running; }
int pe_call_proc(u32 proc, u32 hwnd, u32 msg, u32 wp, u32 lp, u32 *out) { return vm_call_nested(proc, hwnd, msg, wp, lp, out); }

void pe_run_slice(void)
{
    if (!app_running) return;
    g_vm.blocked = 0;
    vm_run(&g_vm, 200000);
    if (!g_vm.running) {
        app_running = 0;
        vm_current = 0;
        extern void gui_repaint_all(void);
        gui_repaint_all();
    }
}

/* ---- load a PE32 file into memory (image mapped at APP_BASE virtually) ---- */
int pe_load(const char *path, u8 **image_out, u32 *size_out)
{
    u8 *data; u32 size;
    if (!fs_open(path, &data, &size)) return 0;
    if (size < 0x40 || data[0] != 'M' || data[1] != 'Z') return 0;
    u32 peoff = rd32((u32)data + 0x3C);
    if (data[peoff] != 'P' || data[peoff+1] != 'E') return 0;
    /* COFF header follows the 4-byte "PE\0\0" signature */
    u16 nsec = *(u16*)(data + peoff + 4 + 2);
    u16 optsz = *(u16*)(data + peoff + 4 + 16);
    u32 opt = (u32)data + peoff + 4 + 20;
    u32 size_of_image = rd32(opt + 56);
    u32 entry_rva = rd32(opt + 16);
    /* The image must live at its preferred base (APP_BASE) *physically*:
     * the kernel is flat (no paging), so this makes every app virtual
     * address a real address.  That lets the Win32 API layer dereference
     * app pointers (strings, structs) directly -- no translation needed. */
    if (size_of_image > APP_IMAGE_MAX) return 0;
    static u32 img_cleared = 0;
    u8 *img = (u8*)APP_BASE;
    u32 clear_sz = size_of_image > img_cleared ? size_of_image : img_cleared;
    memset(img, 0, clear_sz);
    img_cleared = size_of_image;
    u32 hdrs_size = rd32(opt + 60);
    memcpy(img, data, hdrs_size < size ? hdrs_size : size);
    u32 secs = opt + optsz;          /* absolute address of the section table */
    for (int i = 0; i < nsec; i++) {
        u8 *sh = (u8*)(secs + i * 40);
        u32 vsize = *(u32*)(sh + 8), vaddr = *(u32*)(sh + 12);
        u32 rawsize = *(u32*)(sh + 16), rawptr = *(u32*)(sh + 20);
        if (rawptr + rawsize <= size)
            memcpy(img + vaddr, data + rawptr, rawsize);
    }
    /* resolve the import directory: write real function pointers into the IAT */
    u32 imp_rva = rd32(opt + 96);
    if (imp_rva) {
        u8 *d = img + imp_rva;
        for (;;) {
            u32 ilt = *(u32*)d, ts = *(u32*)(d + 4), fc = *(u32*)(d + 8), name_rva = *(u32*)(d + 12), iat = *(u32*)(d + 16);
            if (!ilt && !name_rva && !iat) break;
            const char *dll = (const char*)(img + name_rva);
            u32 *lookup = (u32*)(img + (ilt ? ilt : iat));
            u32 *slots = (u32*)(img + iat);
            for (int i = 0; lookup[i]; i++) {
                u32 v = lookup[i];
                const char *fname = (v & 0x80000000) ? 0 : (const char*)(img + v + 2);
                u32 addr = 0;
                if (fname) {
                    for (int k = 0; k < winapi_export_count; k++)
                        if (!strcmp(winapi_exports[k].name, fname)) { addr = (u32)winapi_exports[k].fn; break; }
                    if (!addr) serial_printf("[pe] unresolved import %s!%s\n", dll, fname);
                }
                if (!addr) addr = (u32)winapi_exports[0].fn;
                slots[i] = addr;
            }
            d += 20;
        }
    }
    g_entry_rva = entry_rva;
    *image_out = img;
    *size_out = size_of_image;
    return 1;
}

int pe_run_file(const char *name)
{
    char path[80];
    int i = 0;
    for (; i < 70 && name[i]; i++) path[i] = name[i];
    path[i] = 0;
    int len = i;
    if (len < 4 || path[len-4] != '.' || (path[len-3]|32) != 'e' || (path[len-2]|32) != 'x' || (path[len-1]|32) != 'e') {
        path[len++] = '.'; path[len++] = 'e'; path[len++] = 'x'; path[len++] = 'e'; path[len] = 0;
    }
    if (app_running) {
        /* terminate the previous app and start the new one */
        app_running = 0; vm_current = 0;
        extern void gui_close_all_app_windows(void);
        gui_close_all_app_windows();
    }
    u8 *img; u32 sz;
    if (!pe_load(path, &img, &sz)) {
        serial_printf("[pe] failed to load %s\n", path);
        return 0;
    }
    memset(&g_vm, 0, sizeof(g_vm));
    g_app_img = img; g_app_size = sz;
    u8 *stack = (u8*)heap_alloc(0x20000);
    if (!stack) return 0;
    g_vm.reg[R_ESP] = (u32)(stack + 0x20000 - 16);
    g_vm.running = 1;
    g_vm.eip = g_app_base + g_entry_rva;
    vm_current = &g_vm;
    app_running = 1;
    serial_printf("[pe] started %s (entry %x, %d bytes)\n", path, g_vm.eip, sz);
    return 1;
}
