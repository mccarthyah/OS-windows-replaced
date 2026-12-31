/* Win32-style API implementation.  Each win32_<Name> uses stdcall so it can
 * be called directly by the (interpreted) PE application code.  When called
 * from native kernel code the callee pops the arguments, which is fine
 * because we always leave the stack balanced. */

#include "types.h"
#include "gui.h"
#include "video.h"
#include "kbd.h"
#include "fs.h"
#include "thread.h"
#include "serial.h"
#include "pe.h"

typedef struct { s32 left, top, right, bottom; } RECT;
typedef struct { s32 x, y; } POINT;
typedef struct { u32 message; u32 wParam; u32 lParam; u32 time; POINT pt; } MSG;
#define BORDER_W 3

#define WINAPI __attribute__((stdcall))

extern void *heap_alloc(size_t size);
extern window_t *win_from_hwnd(u32 hwnd);
extern u32 get_tick_count(void);
extern gdi_state_t *gdi_state(void);
extern int gdi_text_width(const char *s, int len);
extern void gdi_text(int x, int y, const char *s, int len, u32 fg, u32 bg, int opaque);
extern void gdi_line(int x1, int y1, int x2, int y2, u32 color, int width);
extern void gdi_reset_dc(void);


/* ------------------------------------------------------------------ */
/* small library helpers                                               */
/* ------------------------------------------------------------------ */
static char *arena_alloc(u32 size)
{
    char *p = (char*)heap_alloc(size);
    return p;
}

static char cmdline_buf[128] = "notepad.exe";

/* ------------------------------------------------------------------ */
/* process / file handles                                              */
/* ------------------------------------------------------------------ */
#define MAX_OPEN_FILES 8
struct open_file { int used; u8 *data; u32 size; u32 pos; int is_std; };
static struct open_file open_files[MAX_OPEN_FILES];
static u32 last_error = 0;

static struct open_file *h2f(u32 h)
{
    if (h >= 0x10000 && h < 0x10000 + MAX_OPEN_FILES) {
        struct open_file *f = &open_files[h - 0x10000];
        if (f->used) return f;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* KERNEL32                                                            */
/* ------------------------------------------------------------------ */
u32 WINAPI win32_GetTickCount(void) { return get_tick_count() * 10; }  /* 100Hz -> ms */

void WINAPI win32_Sleep(u32 ms)
{
    (void)ms;   /* the interpreter yields the slice for the duration */
}

u32 WINAPI win32_GetLastError(void) { return last_error; }
void WINAPI win32_SetLastError(u32 e) { last_error = e; }

char *WINAPI win32_GetCommandLineA(void) { return cmdline_buf; }

int WINAPI win32_lstrlenA(const char *s) { return s ? (int)strlen(s) : 0; }
char *WINAPI win32_lstrcpyA(char *d, const char *s) { return strcpy(d, s); }
char *WINAPI win32_lstrcpynA(char *d, const char *s, int n)
{
    if (n <= 0) return d;
    int i = 0;
    for (; i < n - 1 && s[i]; i++) d[i] = s[i];
    d[i] = 0;
    return d;
}
char *WINAPI win32_lstrcatA(char *d, const char *s) { return strcat(d, s); }
int WINAPI win32_lstrcmpA(const char *a, const char *b) { return strcmp(a, b); }
int WINAPI win32_lstrcmpiA(const char *a, const char *b)
{
    while (*a && *b) {
        char ca = *a, cb = *b;
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return (u8)*a - (u8)*b;
}

void *WINAPI win32_GlobalAlloc(u32 flags, u32 size) { return heap_alloc(size ? size : 1); }
void *WINAPI win32_GlobalFree(void *p) { return 0; }
void *WINAPI win32_LocalAlloc(u32 flags, u32 size) { return heap_alloc(size ? size : 1); }
void *WINAPI win32_LocalFree(void *p) { return 0; }
void *WINAPI win32_GetProcessHeap(void) { return (void*)0x1234; }
void *WINAPI win32_HeapAlloc(void *h, u32 flags, u32 size) { return heap_alloc(size ? size : 1); }
u32   WINAPI win32_HeapFree(void *h, u32 flags, void *p) { return 1; }
void *WINAPI win32_HeapReAlloc(void *h, u32 flags, void *p, u32 size)
{
    void *n = heap_alloc(size ? size : 1);
    if (n && p) memcpy(n, p, size);
    return n;
}

void *WINAPI win32_CreateFileA(const char *name, u32 access, u32 share, void *sec, u32 disp, u32 flags, void *templ)
{
    if (!name) { last_error = 2; return (void*)-1; }
    /* standard handles: "CONOUT$" / "CONIN$" / "STD_OUTPUT_HANDLE" etc. */
    if (!strcmp(name, "CONOUT$") || !strcmp(name, "STDOUT") || !strcmp(name, "CON")) {
        /* find a free slot for a console handle */
        for (int i = 0; i < MAX_OPEN_FILES; i++)
            if (!open_files[i].used) { open_files[i].used = 1; open_files[i].is_std = 1; open_files[i].data = 0; open_files[i].size = 0; open_files[i].pos = 0; return (void*)(0x10000 + i); }
    }
    u8 *data; u32 size;
    if (!fs_open(name, &data, &size)) { last_error = 2; return (void*)-1; }
    for (int i = 0; i < MAX_OPEN_FILES; i++)
        if (!open_files[i].used) {
            open_files[i].used = 1; open_files[i].is_std = 0;
            open_files[i].data = data; open_files[i].size = size; open_files[i].pos = 0;
            return (void*)(0x10000 + i);
        }
    last_error = 4;
    return (void*)-1;
}

u32 WINAPI win32_ReadFile(void *h, void *buf, u32 n, u32 *readp, void *ovl)
{
    struct open_file *f = h2f((u32)h);
    if (!f) { last_error = 6; if (readp) *readp = 0; return 0; }
    if (f->is_std) { if (readp) *readp = 0; return 1; }
    u32 avail = f->size - f->pos;
    u32 cnt = n < avail ? n : avail;
    memcpy(buf, f->data + f->pos, cnt);
    f->pos += cnt;
    if (readp) *readp = cnt;
    return 1;
}

u32 WINAPI win32_WriteFile(void *h, const void *buf, u32 n, u32 *written, void *ovl)
{
    struct open_file *f = h2f((u32)h);
    if (!f) { last_error = 6; if (written) *written = 0; return 0; }
    if (f->is_std) {
        /* write to serial debug console */
        const char *s = (const char*)buf;
        for (u32 i = 0; i < n; i++) serial_putc(s[i]);
        if (written) *written = n;
        return 1;
    }
    if (written) *written = 0;
    return 0;
}

u32 WINAPI win32_CloseHandle(void *h)
{
    struct open_file *f = h2f((u32)h);
    if (f) { f->used = 0; f->data = 0; return 1; }
    return 1;
}

u32 WINAPI win32_GetFileSize(void *h, u32 *hi)
{
    struct open_file *f = h2f((u32)h);
    if (!f) return 0xFFFFFFFF;
    if (hi) *hi = 0;
    return f->size;
}

u32 WINAPI win32_SetFilePointer(void *h, s32 dist, s32 *hi, u32 method)
{
    struct open_file *f = h2f((u32)h);
    if (!f) return 0xFFFFFFFF;
    s32 base = 0;
    if (method == 1) base = (s32)f->pos;
    else if (method == 2) base = (s32)f->size;
    s32 np = base + dist;
    if (np < 0) np = 0;
    if (np > (s32)f->size) np = (s32)f->size;
    f->pos = (u32)np;
    return f->pos;
}

void *WINAPI win32_GetModuleHandleA(const char *name)
{
    /* The CRT validates the module header of the running image (MZ/PE), so
     * a NULL module means the app's own image base. */
    if (!name) return (void*)pe_image_base();
    return (void*)0x400000;
}
void *WINAPI win32_LoadLibraryA(const char *name)
{
    /* No DLLs exist: hand back a non-null handle so callers can fail softly. */
    (void)name;
    return (void*)0x400000;
}
void *WINAPI win32_GetProcAddress(void *mod, const char *name)
{
    extern u32 win32_find_export(const char *name);
    return (void*)win32_find_export(name);
}

void WINAPI win32_ExitProcess(u32 code)
{
    extern void win32_app_exit(u32 code);
    win32_app_exit(code);
}
void WINAPI win32_ExitThread(u32 code) { win32_ExitProcess(code); }
u32 WINAPI win32_GetCurrentThreadId(void) { extern int thread_current_id(void); return (u32)thread_current_id(); }
u32 WINAPI win32_GetCurrentProcessId(void) { return 1; }
void *WINAPI win32_GetCurrentProcess(void) { return (void*)0xFFFFFFFF; }
void *WINAPI win32_VirtualAlloc(void *addr, u32 size, u32 type, u32 prot) { return heap_alloc(size); }
u32 WINAPI win32_VirtualFree(void *addr, u32 size, u32 type) { return 1; }
u32 WINAPI win32_DeleteFileA(const char *name) { return 0; }
void WINAPI win32_GetSystemTimeAsFileTime(void *ft)
{
    /* 100ns ticks since 1601-01-01: just boot ticks for now */
    u64 t = (u64)get_tick_count() * 10000000ULL / 100ULL + 11644473600ULL * 10000000ULL;
    *(u64*)ft = t;
}

/* ------------------------------------------------------------------ */
/* GDI32                                                               */
/* ------------------------------------------------------------------ */
static u32 gdi_argb(u32 c) { return c & 0xFFFFFF; }

static inline void gpx(int x, int y, u32 c)
{
    /* translate client coordinates to screen through the DC origin */
    gdi_state_t *s = gdi_state();
    x += s->org_x; y += s->org_y;
    if (x < 0 || y < 0 || x >= (int)v_width || y >= (int)v_height) return;
    video_pixel((u32)x, (u32)y, c);
}

u32 WINAPI win32_SetTextColor(void *hdc, u32 color) { gdi_state_t *s = gdi_state(); u32 o = s->text_color; s->text_color = gdi_argb(color); return o; }
u32 WINAPI win32_SetBkColor(void *hdc, u32 color) { gdi_state_t *s = gdi_state(); u32 o = s->bk_color; s->bk_color = gdi_argb(color); return o; }
u32 WINAPI win32_SetBkMode(void *hdc, int mode) { gdi_state_t *s = gdi_state(); int o = s->bk_mode; s->bk_mode = mode; return (u32)o; }
void *WINAPI win32_CreateSolidBrush(u32 color) { return (void*)(color | 0x02000000u); }
void *WINAPI win32_CreatePen(int style, int width, u32 color) { return (void*)(color | 0x04000000u); }
void *WINAPI win32_GetStockObject(int idx) { return (void*)(0x02000000u | 0xF0F0F0u); }

u32 WINAPI win32_FillRect(void *hdc, const RECT *r, void *brush)
{
    gdi_state_t *s = gdi_state();
    u32 color = (u32)brush;
    if ((color & 0x0F000000u) == 0x02000000u) color &= 0xFFFFFF; else color = s->brush_color;
    for (int y = r->top; y < r->bottom; y++)
        for (int x = r->left; x < r->right; x++) gpx(x, y, color);
    return 1;
}

u32 WINAPI win32_Rectangle(void *hdc, int l, int t, int r, int b)
{
    gdi_state_t *s = gdi_state();
    for (int y = t; y <= b; y++) for (int x = l; x <= r; x++) {
        if (y == t || y == b || x == l || x == r) gpx(x, y, s->pen_color);
        else gpx(x, y, s->brush_color);
    }
    return 1;
}

static void fill_ellipse_scan(int l, int t, int r, int b, u32 fill, int outline_only, u32 outline)
{
    int cx = (l + r) / 2, cy = (t + b) / 2;
    int rx = (r - l) / 2, ry = (b - t) / 2;
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    for (int y = -ry; y <= ry; y++) {
        int dy = y;
        /* half width at this y */
        int w = rx;
        for (int x = -rx; x <= rx; x++) {
            /* ellipse equation x^2/rx^2 + y^2/ry^2 <= 1 */
            if ((long long)x*x*ry*ry + (long long)dy*dy*rx*rx <= (long long)rx*rx*ry*ry) {
                w = x;
                if (!outline_only) gpx(cx + x, cy + y, fill);
            }
        }
        if (outline_only) {
            /* outline of this row: leftmost and rightmost inside points */
            int xl = 0, xr = 0, found = 0;
            for (int x = -rx; x <= rx; x++) {
                if ((long long)x*x*ry*ry + (long long)dy*dy*rx*rx <= (long long)rx*rx*ry*ry) {
                    if (!found) { xl = x; found = 1; }
                    xr = x;
                }
            }
            if (found) { gpx(cx+xl, cy+y, outline); gpx(cx+xr, cy+y, outline); gpx(cx+xl+1, cy+y, outline); gpx(cx+xr-1, cy+y, outline); }
        }
    }
}

u32 WINAPI win32_Ellipse(void *hdc, int l, int t, int r, int b)
{
    gdi_state_t *s = gdi_state();
    fill_ellipse_scan(l, t, r, b, s->brush_color, 0, s->pen_color);
    /* outline */
    int cx = (l + r) / 2, cy = (t + b) / 2;
    int rx = (r - l) / 2, ry = (b - t) / 2;
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    int prevx = 0, prevy = 0;
    for (int i = 0; i <= 360; i += 3) {
        /* integer param */
        int x = cx + (rx * (i < 90 ? (90 - i) : (i < 180 ? (i - 90) : (i < 270 ? (i - 180) : (i - 270)))) ) / 90;
        int y = cy + (ry * (i < 90 ? i : (i < 180 ? (180 - i) : (i < 270 ? (i - 180) : (360 - i))))) / 90;
        if (i) gdi_line(prevx, prevy, x, y, s->pen_color, s->pen_width);
        prevx = x; prevy = y;
    }
    return 1;
}

u32 WINAPI win32_MoveToEx(void *hdc, int x, int y, void *old)
{
    gdi_state_t *s = gdi_state();
    if (old) { ((POINT*)old)->x = s->pen_x; ((POINT*)old)->y = s->pen_y; }
    s->pen_x = x + s->org_x; s->pen_y = y + s->org_y;
    return 1;
}

u32 WINAPI win32_LineTo(void *hdc, int x, int y)
{
    gdi_state_t *s = gdi_state();
    int gx = x + s->org_x, gy = y + s->org_y;
    gdi_line(s->pen_x, s->pen_y, gx, gy, s->pen_color, s->pen_width);
    s->pen_x = gx; s->pen_y = gy;
    return 1;
}

u32 WINAPI win32_SetPixel(void *hdc, int x, int y, u32 color)
{
    gpx(x, y, color & 0xFFFFFF);
    return color;
}

u32 WINAPI win32_GetPixel(void *hdc, int x, int y)
{
    return video_getpixel((u32)x, (u32)y);
}

u32 WINAPI win32_TextOutA(void *hdc, int x, int y, const char *str, int len)
{
    gdi_state_t *gs = gdi_state();
    gdi_text(x + gs->org_x, y + gs->org_y, str, len, gs->text_color, gs->bk_color, gs->bk_mode == OPAQUE);
    return 1;
}

u32 WINAPI win32_DrawTextA(void *hdc, const char *text, int len, RECT *r, u32 fmt)
{
    gdi_state_t *s = gdi_state();
    if (len < 0) len = (int)strlen(text);
    int x = r->left, y = r->top;
    if (fmt & DT_CENTER) x = r->left + (r->right - r->left - len * 8) / 2;
    else if (fmt & DT_RIGHT) x = r->right - len * 8;
    if (fmt & DT_VCENTER) y = r->top + (r->bottom - r->top - 8) / 2;
    if (fmt & DT_SINGLELINE) {
        gdi_text(x + s->org_x, y + s->org_y, text, len, s->text_color, s->bk_color, s->bk_mode == OPAQUE);
        return 8;
    }
    /* multi-line: word-wrap within rect width */
    int w = r->right - r->left;
    int cpl = w / 8; if (cpl < 1) cpl = 1;
    int i = 0, col = 0, line_start = 0;
    int lines = 0;
    while (i <= len) {
        if (i == len || text[i] == '\n' || col >= cpl) {
            gdi_text(x + s->org_x, y + s->org_y, text + line_start, i - line_start, s->text_color, s->bk_color, s->bk_mode == OPAQUE);
            y += 14; lines++;
            if (i == len) break;
            if (text[i] == '\n') { line_start = i + 1; col = 0; i++; }
            else { line_start = i; col = 0; }
        } else { col++; i++; }
    }
    return lines * 14;
}


void *WINAPI win32_CreateBitmap(int w, int h, u32 planes, u32 bpp, const void *bits)
{
    u32 *buf = (u32*)heap_alloc(w * h * 4);
    if (!buf) return 0;
    if (bits) memcpy(buf, bits, w * h * (bpp == 32 ? 4 : 1));
    return buf;
}

u32 WINAPI win32_GetTextExtentPoint32A(void *hdc, const char *s, int len, void *size)
{
    if (len < 0) len = (int)strlen(s);
    ((POINT*)size)->x = len * 8; ((POINT*)size)->y = 8;
    return 1;
}

u32 WINAPI win32_PatBlt(void *hdc, int x, int y, int w, int h, u32 rop)
{
    gdi_state_t *s = gdi_state();
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) gpx(x+i, y+j, s->brush_color);
    return 1;
}
u32 WINAPI win32_SetViewportOrgEx(void *hdc, int x, int y, void *old) { return 1; }

/* ------------------------------------------------------------------ */
/* USER32                                                              */
/* ------------------------------------------------------------------ */
u32 WINAPI win32_MessageBoxA(void *hwnd, const char *text, const char *cap, u32 type)
{
    return (u32)gui_message_box(text ? text : "", cap ? cap : "", type);
}

static u32 class_procs[64];
static char class_names[64][32];
static int nclasses = 0;
static u32 register_class(u32 proc)
{
    if (nclasses >= 64) return 0;
    class_procs[nclasses] = proc;
    class_names[nclasses][0] = 0;
    nclasses++;
    return nclasses;
}

/* shared registration used by both the ANSI and Unicode entry points */
u32 win32_register_class_impl(u32 proc, const char *name)
{
    /* re-registering the same class name just updates its window procedure */
    for (int i = 0; i < nclasses; i++)
        if (name && !strcmp(class_names[i], name)) {
            class_procs[i] = proc;
            return (u32)(i + 1);
        }
    if (nclasses >= 64) return 0;
    class_procs[nclasses] = proc;
    strncpy(class_names[nclasses], name ? name : "", 31);
    class_names[nclasses][31] = 0;
    nclasses++;
    return (u32)nclasses;
}

const char *win32_class_name_for_atom(u32 atom)
{
    if (atom >= 1 && (int)atom <= nclasses) return class_names[atom - 1];
    return 0;
}

u32 WINAPI win32_RegisterClassA(const void *wc)
{
    /* WNDCLASSA: +4 lpfnWndProc, +36 lpszClassName */
    const char *name = *(const char*const*)((const u8*)wc + 36);
    u32 proc = *(const u32*)((const u8*)wc + 4);
    return win32_register_class_impl(proc, name);
}
u32 WINAPI win32_RegisterClassExA(const void *wc)
{
    /* WNDCLASSEXA: +8 lpfnWndProc, +40 lpszClassName */
    const char *name = *(const char*const*)((const u8*)wc + 40);
    u32 proc = *(const u32*)((const u8*)wc + 8);
    return win32_register_class_impl(proc, name);
}

static u32 class_proc_for(const char *cls)
{
    for (int i = nclasses - 1; i >= 0; i--)
        if (!strcmp(class_names[i], cls)) return class_procs[i];
    return 0;
}

void *WINAPI win32_CreateWindowExA(u32 ex, const char *cls, const char *title, u32 style,
                                   int x, int y, int w, int h, void *parent, void *menu, void *inst, void *param)
{
    if ((u32)x == CW_USEDEFAULT) { x = 80; y = 60; }
    if ((u32)y == CW_USEDEFAULT) y = 60;
    u32 proc = class_proc_for(cls);
    window_t *nw = win_create(cls, title, style, x, y, w, h, (u32)parent, proc, 0, ex);
    if (!nw) return 0;
    if (parent) nw->id = (int)param;
    nw->style = style;
    /* allocate default text buffer for edit controls */
    u32 s = nw->style;
    if (s == 0) s = style;
    if (cls && (cls[0]=='E'||cls[0]=='e')) {
        nw->text = (char*)heap_alloc(4096);
        if (nw->text) { nw->text_cap = 4096; nw->text_len = 0; nw->text[0] = 0; nw->caret = 0; }
    }
    (void)h; (void)ex;
    if (proc) gui_send_message(nw->hwnd, WM_CREATE, 0, (u32)param);
    return (void*)nw->hwnd;
}

u32 WINAPI win32_ShowWindow(void *hwnd, int cmd)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (!w) return 0;
    if (cmd == SW_HIDE) w->visible = 0;
    else { w->visible = 1; if (!w->parent) { gui_set_focus(w); } }
    gui_repaint_all();
    return 1;
}

u32 WINAPI win32_UpdateWindow(void *hwnd)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (w) win_draw_window(w);
    return 1;
}

u32 WINAPI win32_DestroyWindow(void *hwnd)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (!w) return 0;
    gui_send_message(w->hwnd, WM_DESTROY, 0, 0);
    win_destroy(w);
    gui_repaint_all();
    return 1;
}

u32 WINAPI win32_PostQuitMessage(int code)
{
    msg_post_quit(code);
    return 0;
}

u32 WINAPI win32_PostMessageA(void *hwnd, u32 msg, u32 w, s32 l)
{
    return (u32)msg_post((u32)hwnd, msg, w, l);
}

/* synchronous SendMessage: call the window procedure directly */
u32 WINAPI win32_SendMessageA(void *hwnd, u32 msg, u32 w, s32 l)
{
    return gui_send_message((u32)hwnd, msg, w, l);
}

u32 WINAPI win32_DefWindowProcA(void *hwnd, u32 msg, u32 w, s32 l)
{
    (void)hwnd; (void)w; (void)l;
    switch (msg) {
    case WM_CLOSE:
        win32_DestroyWindow(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    }
    return 0;
}

u32 WINAPI win32_GetMessageA(MSG *msg, void *hwnd, u32 min, u32 max)
{
    wmsg_t m;
    if (!msg_peek(&m, (u32)hwnd, min, max, 1)) return 0;   /* slice yield happens in the interpreter */
    msg->message = m.message; msg->wParam = m.wParam; msg->lParam = (u32)m.lParam;
    msg->time = m.time; msg->pt.x = m.x; msg->pt.y = m.y;
    extern u32 gui_msg_hwnd;
    gui_msg_hwnd = m.hwnd;
    if (m.message == WM_QUIT) return 0;
    return 1;
}
u32 gui_msg_hwnd = 0;

u32 WINAPI win32_PeekMessageA(MSG *msg, void *hwnd, u32 min, u32 max, u32 remove)
{
    wmsg_t m;
    if (msg_peek(&m, (u32)hwnd, min, max, (int)remove)) {
        msg->message = m.message; msg->wParam = m.wParam; msg->lParam = (u32)m.lParam;
        msg->time = m.time; msg->pt.x = m.x; msg->pt.y = m.y;
        gui_msg_hwnd = m.hwnd;
        return 1;
    }
    return 0;
}

u32 WINAPI win32_TranslateMessage(const MSG *msg) { (void)msg; return 0; }

u32 WINAPI win32_DispatchMessageA(const MSG *msg)
{
    extern u32 gui_msg_hwnd;
    window_t *w = win_from_hwnd(gui_msg_hwnd);
    if (!w || !w->proc) return 0;
    return gui_send_message(w->hwnd, msg->message, msg->wParam, (s32)msg->lParam);
}

u32 WINAPI win32_InvalidateRect(void *hwnd, const void *r, int erase)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (w) gui_repaint_all();
    return 1;
}
u32 WINAPI win32_GetClientRect(void *hwnd, RECT *r)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (!w || !r) return 0;
    r->left = 0; r->top = 0; r->right = w->cx; r->bottom = w->cy;
    return 1;
}
u32 WINAPI win32_GetWindowRect(void *hwnd, RECT *r)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (!w || !r) return 0;
    r->left = w->x; r->top = w->y; r->right = w->x + w->w; r->bottom = w->y + w->h;
    return 1;
}
u32 WINAPI win32_SetWindowTextA(void *hwnd, const char *text)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (!w) return 0;
    win_set_title(w, text ? text : "");
    if (w->text && text) {
        /* Edit controls store LF only; strip CR from CRLF input. */
        int j = 0;
        for (int i = 0; text[i] && j < w->text_cap - 1; i++)
            if (text[i] != '\r') w->text[j++] = text[i];
        w->text[j] = 0;
        w->text_len = j; w->caret = j;
    }
    if (!w->parent) { gui_repaint_all(); }
    else { window_t *p = win_from_hwnd(w->parent); if (p) win_draw_window(p); }
    return 1;
}
u32 WINAPI win32_GetWindowTextA(void *hwnd, char *buf, int max)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (!w || !buf || max <= 0) return 0;
    const char *src = w->text ? w->text : w->title;
    strncpy(buf, src, max - 1);
    buf[max-1] = 0;
    return (int)strlen(buf);
}

static struct wtimer wtimers[32];
u32 WINAPI win32_SetTimer(void *hwnd, u32 id, u32 ms, void *proc)
{
    for (int i = 0; i < 32; i++) {
        if (!wtimers[i].used) {
            wtimers[i].used = 1; wtimers[i].hwnd = (u32)hwnd; wtimers[i].id = id ? id : (u32)(i + 1);
            wtimers[i].interval = ms / 10 ? ms / 10 : 1; wtimers[i].last = get_tick_count();
            return wtimers[i].id;
        }
    }
    return 0;
}
u32 WINAPI win32_KillTimer(void *hwnd, u32 id)
{
    for (int i = 0; i < 32; i++)
        if (wtimers[i].used && wtimers[i].hwnd == (u32)hwnd && wtimers[i].id == id) { wtimers[i].used = 0; return 1; }
    return 0;
}
void gui_check_timers(void)
{
    u32 now = get_tick_count();
    for (int i = 0; i < 32; i++) {
        if (wtimers[i].used && (u32)(now - wtimers[i].last) >= wtimers[i].interval) {
            wtimers[i].last = now;
            gui_post_message(wtimers[i].hwnd, WM_TIMER, wtimers[i].id, 0);
        }
    }
}

u32 WINAPI win32_GetKeyState(int vk) { (void)vk; return 0; }
u32 WINAPI win32_GetAsyncKeyState(int vk)
{
    if (vk == VK_LBUTTON) return (mouse_buttons & 1) ? 0x8000 : 0;
    if (vk == VK_RBUTTON) return (mouse_buttons & 2) ? 0x8000 : 0;
    return 0;
}
u32 WINAPI win32_GetSystemMetrics(int idx)
{
    switch (idx) {
    case 0: case 76: case 78: return v_width;     /* CXSCREEN / XVIRTUALSCREEN */
    case 1: case 77: case 79: return v_height - 30; /* CYSCREEN / YVIRTUALSCREEN (minus taskbar) */
    case 2: return 17;                            /* SM_CXVSCROLL */
    case 3: return 17;                            /* SM_CYHSCROLL */
    case 4: return 22;                            /* SM_CYCAPTION */
    case 5: case 6: return 3;                     /* SM_CXBORDER / CYBORDER */
    case 11: case 12: return 32;                  /* SM_CXICON / CYICON */
    case 32: case 33: return 3;                   /* SM_CXFRAME / CYFRAME */
    case 45: case 46: return 16;                  /* SM_CXMINTRACK */
    case 49: case 50: return 16;                  /* SM_CXSMICON / CYSMICON */
    case 80: return 1;                            /* SM_CMONITORS */
    case 43: return 0;                            /* SM_SWAPBUTTON */
    }
    return 0;
}
static void dc_set_origin(window_t *w)
{
    gdi_state_t *s = gdi_state();
    if (w) {
        if (w->parent) { s->org_x = win_client_x(win_from_hwnd(w->parent) ? win_from_hwnd(w->parent) : w) + w->x;
                         s->org_y = win_client_y(win_from_hwnd(w->parent) ? win_from_hwnd(w->parent) : w) + w->y; }
        else { s->org_x = win_client_x(w); s->org_y = win_client_y(w); }
    }
}
void *WINAPI win32_BeginPaint(void *hwnd, void *ps)
{
    gdi_reset_dc();
    window_t *w = win_from_hwnd((u32)hwnd);
    dc_set_origin(w);
    if (w && ps) {
        /* PAINTSTRUCT: +4 hdc, +8 fErase, +12 rcPaint */
        *(u32*)((u8*)ps + 4) = 0x7777;
        RECT *r = (RECT*)((u8*)ps + 12);
        r->left = 0; r->top = 0; r->right = w->cx; r->bottom = w->cy;
    }
    return (void*)0x7777;
}
u32 WINAPI win32_EndPaint(void *hwnd, const void *ps) { (void)hwnd; (void)ps; return 1; }
void *WINAPI win32_GetDC(void *hwnd) { gdi_reset_dc(); dc_set_origin(win_from_hwnd((u32)hwnd)); return (void*)0x7777; }
u32 WINAPI win32_ReleaseDC(void *hwnd, void *hdc) { return 1; }
void *WINAPI win32_LoadCursorA(void *inst, const char *name) { return (void*)0x100; }
void *WINAPI win32_LoadIconA(void *inst, const char *name) { return (void*)0x200; }
void *WINAPI win32_SetFocus(void *hwnd)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    window_t *o = win_active;
    if (w) { if (w->parent) gui_set_focus_child(w); else gui_set_focus(w); }
    return (void*)(o ? o->hwnd : 0);
}
void *WINAPI win32_GetFocus(void) { window_t *c = gui_focused_child(); return (void*)(c ? c->hwnd : (win_active ? win_active->hwnd : 0)); }
u32 WINAPI win32_IsWindowVisible(void *hwnd) { window_t *w = win_from_hwnd((u32)hwnd); return w && w->visible; }
u32 WINAPI win32_MoveWindow(void *hwnd, int x, int y, int w, int h, int repaint)
{
    window_t *win = win_from_hwnd((u32)hwnd);
    if (!win) return 0;
    win->x = x; win->y = y;
    win->cx = w; win->cy = h;
    if (win->parent) { win->w = w; win->h = h; }
    else if (win->style & (WS_CAPTION|WS_BORDER)) {
        win->w = w + 2*BORDER_W; win->h = h + 24 + ((win->style & WS_BORDER) ? BORDER_W : 0);
    } else { win->w = w; win->h = h; }
    if (repaint) gui_repaint_all();
    return 1;
}
u32 WINAPI win32_SetForegroundWindow(void *hwnd) { window_t *w = win_from_hwnd((u32)hwnd); if (w) gui_set_focus(w); return 1; }
void *WINAPI win32_SetCapture(void *hwnd) { return 0; }
u32 WINAPI win32_ReleaseCapture(void) { return 1; }
void *WINAPI win32_GetCapture(void) { return 0; }
void *WINAPI win32_SetCursor(void *cur) { return 0; }
u32 WINAPI win32_GetCursorPos(POINT *pt) { if (pt) { pt->x = mouse_x; pt->y = mouse_y; } return 1; }
u32 WINAPI win32_SetCursorPos(int x, int y) { extern int mouse_x, mouse_y; mouse_x = x; mouse_y = y; return 1; }
u32 WINAPI win32_GetWindowLongA(void *hwnd, int idx)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (!w) return 0;
    if (idx == -12) return (u32)w->id;
    if (idx == -21) return w->userdata;
    if (idx == -16) return w->proc;
    return 0;
}
u32 WINAPI win32_SetWindowLongA(void *hwnd, int idx, u32 val)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (!w) return 0;
    if (idx == -12) { int old = w->id; w->id = (int)val; return (u32)old; }
    if (idx == -21) { u32 old = w->userdata; w->userdata = val; return old; }
    if (idx == -16) { u32 old = w->proc; w->proc = val; return old; }
    return 0;
}
u32 WINAPI win32_SetWindowPos(void *hwnd, void *after, int x, int y, int cx, int cy, u32 flags)
{
    window_t *w = win_from_hwnd((u32)hwnd);
    if (!w) return 0;
    if (!(flags & 0x0002)) { w->x = x; }
    if (!(flags & 0x0001)) { w->y = y; }
    if (!(flags & 0x0002) && cx) { w->cx = cx; w->w = cx + 2*BORDER_W; }
    if (!(flags & 0x0001) && cy) { w->cy = cy; w->h = cy + 24; }
    gui_repaint_all();
    return 1;
}
u32 WINAPI win32_IsWindow(void *hwnd) { return win_from_hwnd((u32)hwnd) != 0; }
void *WINAPI win32_GetDesktopWindow(void) { return (void*)0; }
u32 WINAPI win32_EnableWindow(void *hwnd, int enable) { window_t *w = win_from_hwnd((u32)hwnd); if (w) w->enabled = enable; return 1; }
u32 WINAPI win32_SetLayeredWindowAttributes(void *hwnd, u32 key, u8 alpha, u32 flags) { return 1; }

/* ------------------------------------------------------------------ */
/* message dispatch                                                    */
/* ------------------------------------------------------------------ */
int gui_post_message(u32 hwnd, u32 msg, u32 wparam, s32 lparam)
{
    return msg_post(hwnd, msg, wparam, lparam);
}

u32 gui_send_message(u32 hwnd, u32 msg, u32 wparam, s32 lparam)
{
    window_t *w = win_from_hwnd(hwnd);
    if (!w) return 0;
    /* OS-level default handling */
    if (msg == WM_CLOSE && !w->proc) { win_destroy(w); return 0; }
    if (msg == WM_LBUTTONDOWN && !w->proc) {
        if (is_cls(w, "BUTTON")) { w->button_down = 1; return 0; }
    }
    if (msg == WM_LBUTTONUP && !w->proc && is_cls(w, "BUTTON")) { w->button_down = 0; return 0; }
    if (!w->proc) return 0;
    /* Window procedures are PE code: run them through the interpreter. */
    extern int pe_call_proc(u32 proc, u32 hwnd, u32 msg, u32 wp, u32 lp, u32 *out);
    u32 r = 0;
    pe_call_proc(w->proc, w->hwnd, msg, wparam, (u32)lparam, &r);
    return r;
}

void gui_dispatch_paint(window_t *w)
{
    if (!w || !w->proc) {
        /* default: fill client area with button face color */
        RECT r = { 0, 0, w ? w->cx : 0, w ? w->cy : 0 };
        return;
    }
    gui_send_message(w->hwnd, WM_PAINT, 0, 0);
}

/* ------------------------------------------------------------------ */
/* export lookup (for LoadLibrary/GetProcAddress and the PE loader)   */
/* ------------------------------------------------------------------ */
extern const struct { const char *dll; const char *name; void *fn; } winapi_exports[];
extern const int winapi_export_count;

u32 win32_find_export(const char *name)
{
    for (int i = 0; i < winapi_export_count; i++)
        if (!strcmp(winapi_exports[i].name, name)) return (u32)winapi_exports[i].fn;
    return 0;
}

/* Stand-in for imports that no DLL provides: report loudly and return 0 so
 * the app still runs far enough to tell us what it wanted. */
void WINAPI win32_unimplemented(void)
{
    serial_puts("[api] call to an unimplemented import\n");
}

u32 win32_find_export_dll(const char *dll, const char *name)
{
    for (int i = 0; i < winapi_export_count; i++)
        if (winapi_exports[i].dll && !win32_lstrcmpiA(winapi_exports[i].dll, dll) && !strcmp(winapi_exports[i].name, name))
            return (u32)winapi_exports[i].fn;
    /* fall back to name-only lookup */
    return win32_find_export(name);
}

/* kernel-side "run an exe" used by the desktop icons */
int win32_run_exe(const char *name)
{
    extern int pe_run_file(const char *name);
    char buf[64];
    int i = 0;
    for (; i < 63 && name[i]; i++) buf[i] = name[i];
    buf[i] = 0;
    for (int k = 0; k < i; k++) if (buf[k] == ' ') buf[k] = 0;
    return pe_run_file(buf);
}

void win32_app_exit(u32 code)
{
    extern void pe_app_exit(u32 code);
    pe_app_exit(code);
}
