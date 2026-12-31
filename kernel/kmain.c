#include "types.h"
#include "video.h"
#include "serial.h"
#include "kbd.h"

extern void mouse_irq(void);
extern void mouse_init(void);
extern void idt_init(void);
extern void pic_unmask_irq(int irq);
extern void fs_init(void);
extern void gui_init(void);
extern void thread_init(void);
extern void scheduler_start(void);
extern u32 get_tick_count(void);

struct bootinfo *g_bootinfo;

void panic(const char *msg)
{
    cli();
    con_setcolor(0xFF6060, 0x200000);
    con_printf("\n\n*** KERNEL PANIC: %s ***\n", msg);
    serial_printf("\n!!! PANIC: %s\n", msg);
    for (;;) hlt();
}

void *memset(void *d, int c, size_t n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; return d; }
void *memmove(void *d, const void *s, size_t n) {
    u8 *a = d; const u8 *b = s;
    if (a < b) { while (n--) *a++ = *b++; }
    else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
int memcmp(const void *a, const void *b, size_t n) {
    const u8 *x = a, *y = b;
    while (n--) { if (*x != *y) return *x - *y; x++; y++; }
    return 0;
}
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (u8)*a - (u8)*b; }
int strncmp(const char *a, const char *b, size_t n) {
    while (n-- && *a && *a == *b) { a++; b++; }
    if ((int)n < 0) return 0;
    return (u8)*a - (u8)*b;
}
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
char *strncpy(char *d, const char *s, size_t n) { size_t i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
char *strcat(char *d, const char *s) { char *r = d; while (*d) d++; while ((*d++ = *s++)) {} return r; }
char *strchr(const char *s, int c) { for (; *s; s++) if (*s == c) return (char*)s; return c == 0 ? (char*)s : 0; }
int toupper(int c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }
int tolower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
int isdigit(int c) { return c >= '0' && c <= '9'; }
int isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
int isspace(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

/* simple bump allocator for kernel heap */
static u32 heap_cur = 0;
static u32 heap_limit = 0;
void heap_init(u32 start, u32 end) { heap_cur = (start + 15) & ~15u; heap_limit = end; }
void *heap_alloc(size_t size)
{
    size = (size + 15) & ~15u;
    if (heap_cur + size > heap_limit) return 0;
    void *p = (void*)heap_cur;
    heap_cur += size;
    memset(p, 0, size);
    return p;
}

void timer_tick(void)
{
    /* timer ticks are handled in idt.c; nothing to do here in this build */
}

void kmain(struct bootinfo *bi)
{
    g_bootinfo = bi;
    serial_init();
    serial_printf("\n[OS] kernel entered, bootinfo magic=%x\n", bi->magic);

    video_init(bi);
    con_clear();
    con_setcolor(0xE0E0E0, 0x101018);
    con_printf("OS-windows-replaced kernel booting...\n");
    con_printf("video: %dx%d %dbpp pitch=%d lfb=%p\n", bi->width, bi->height, bi->bpp, bi->pitch, bi->lfb_phys);
    con_printf("e820 entries: %d\n", bi->e820_count);

    /* Heap starts AFTER the kernel's own BSS.  It used to start at 3MB,
     * but __bss_end is ~4.4MB (the 3MB video backbuffer plus the IDT, file
     * table, queues and window pool all live in BSS) - allocating there
     * overwrote the kernel's own data.  The ramdisk is loaded at 8MB. */
    {
        extern char __bss_end[];
        u32 hs = ((u32)__bss_end + 0xFFFu) & ~0xFFFu;
        heap_init(hs, 0x800000);
    }

    idt_init();
    con_printf("idt/pic/pit ready\n");

    mouse_init();
    pic_unmask_irq(1);    /* keyboard */
    pic_unmask_irq(12);   /* mouse */
    con_printf("input devices ready\n");

    fs_init();
    con_printf("filesystem ready\n");

    sti();
    gui_init();
    thread_init();
    scheduler_start();
    con_printf("entering desktop loop\n");
    extern void gui_repaint_all(void);
    gui_repaint_all();
    extern int pe_active(void);
    extern void pe_run_slice(void);
    extern void gui_input_pump(void);
    extern void gui_check_timers(void);
    extern void gui_cursor_tick(void);
    for (;;) {
        if (pe_active()) pe_run_slice();
        gui_input_pump();
        gui_check_timers();
        gui_cursor_tick();
        hlt();
    }
}

/* 64-bit division helpers (compiler runtime) */
u64 __udivmoddi4(u64 a, u64 b, u64 *rem)
{
    u64 q = 0, r = a;
    if (!b) { if (rem) *rem = 0; return 0; }
    if (b >> 32 == 0) {
        u32 d = (u32)b;
        if ((a >> 32) == 0) { if (rem) *rem = (u32)a % d; return (u32)a / d; }
        /* 64/32 */
        u64 quot = 0;
        u32 hi = (u32)(a >> 32), lo = (u32)a;
        u64 cur = 0;
        for (int i = 63; i >= 0; i--) {
            cur = (cur << 1) | ((a >> i) & 1);
            if (cur >= d) { cur -= d; quot |= (1ULL << i); }
        }
        if (rem) *rem = cur;
        (void)hi; (void)lo;
        return quot;
    }
    u64 s = 1;
    while (b <= r && !(b & (1ULL << 63))) { b <<= 1; s <<= 1; }
    while (s) {
        if (r >= b) { r -= b; q |= s; }
        b >>= 1; s >>= 1;
    }
    if (rem) *rem = r;
    return q;
}
u64 __udivdi3(u64 a, u64 b) { return __udivmoddi4(a, b, 0); }
u64 __divmoddi4(s64 a, s64 b, s64 *rem)
{
    int negq = 0, negr = 0;
    u64 ua = a < 0 ? (negq ^= 1, negr = 1, (u64)(-a)) : (u64)a;
    u64 ub = b < 0 ? (negq ^= 1, (u64)(-b)) : (u64)b;
    u64 r = 0;
    u64 q = __udivmoddi4(ua, ub, &r);
    if (rem) *rem = negr ? -(s64)r : (s64)r;
    return negq ? -(s64)q : (s64)q;
}
s64 __divdi3(s64 a, s64 b) { return (s64)__divmoddi4(a, b, 0); }
s64 __moddi3(s64 a, s64 b) { s64 r; __divmoddi4(a, b, &r); return r; }
u64 __umoddi3(u64 a, u64 b) { u64 r; __udivmoddi4(a, b, &r); return r; }
