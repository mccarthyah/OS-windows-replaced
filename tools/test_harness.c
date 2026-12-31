/* Freestanding test harness (runs under Unicorn): boots the kernel's
 * interpreter, GUI, Win32 layer and FAT12 reader against the real ramdisk
 * image, without any real hardware.  Build with tools/build_test.sh. */
#include "types.h"
#include "video.h"
#include "serial.h"
#include "fs.h"
#include "gui.h"
#include "thread.h"

extern void gui_init(void);
extern int pe_run_file(const char *name);
extern int pe_active(void);
extern void pe_run_slice(void);
extern void gui_input_pump(void);
extern void gui_cursor_tick(void);
extern void gui_check_timers(void);
static u32 heap_cur = 0x300000, heap_end = 0x7E0000;
struct bootinfo *g_bootinfo;
void heap_init(u32 start, u32 end) { heap_cur = (start+15)&~15u; heap_end = end; }
void *heap_alloc(size_t size) { size = (size+15)&~15u; if (heap_cur + size > heap_end) return 0; void *p = (void*)heap_cur; heap_cur += size; memset(p,0,size); return p; }
void *kmalloc(size_t n) { return heap_alloc(n); }
extern void msg_init(void);
extern int win32_run_exe(const char *name);

/* serial output captured into a RAM buffer (read by the test driver) */
char test_out[65536];
u32 test_out_len = 0;
void serial_putc(char c) { if (test_out_len < sizeof(test_out) - 1) test_out[test_out_len++] = c; test_out[test_out_len] = 0; }
void serial_puts(const char *s) { while (*s) serial_putc(*s++); }
char serial_getc_nonblock(void) { return 0; }
void serial_init(void) {}
void serial_printf(const char *fmt, ...)
{
    u32 *args = (u32*)(&fmt) + 1; int ai = 0;
    for (; *fmt; fmt++) {
        if (*fmt != '%') { serial_putc(*fmt); continue; }
        fmt++;
        if (*fmt == 's') { serial_puts((const char*)args[ai++]); continue; }
        if (*fmt == 'c') { serial_putc((char)args[ai++]); continue; }
        u32 v = args[ai++];
        int base = (*fmt == 'd' || *fmt == 'u') ? 10 : 16;
        char buf[16]; int n = 0;
        if (!v) buf[n++] = '0';
        while (v) { u32 d = v % base; buf[n++] = d < 10 ? '0'+d : 'a'+d-10; v /= base; }
        while (n) serial_putc(buf[--n]);
    }
}

/* hardware stubs: outb/inb are static inline in types.h and execute on the
   emulated CPU as no-ops (no hardware), so nothing to override here */
/* The harness has no PIT, so drive the clock from the slice loop: every
   emulated timeslice advances time by 10 ms (one 100 Hz tick). */
u32 harness_ticks = 100;
u32 get_tick_count(void) { return harness_ticks; }
u32 get_tick_hz(void) { return 100; }
int thread_current_id(void) { return 0; }
thread_t *thread_current(void) { return 0; }
void thread_sleep(u32 ms) { (void)ms; }
void thread_exit(void) {}
void thread_yield(void) {}
void panic(const char *msg) { serial_puts("PANIC: "); serial_puts(msg); serial_puts("\n"); for(;;){} }
int mouse_x = 320, mouse_y = 240, mouse_buttons = 0, mouse_delta_x = 0, mouse_delta_y = 0;
void mouse_init(void) {}
void mouse_irq(void) {}
int kbd_available(void) { return 0; }
int kbd_getchar(void) { return -1; }
int kbd_shifts(void) { return 0; }
int kbd_is_down(int sc) { (void)sc; return 0; }
void kb_init(void) {}

/* framebuffer at a fixed physical address filled by the test driver */
#define FB_ADDR 0x04000000
void *memset(void *d, int c, size_t n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; return d; }
void *memmove(void *d, const void *s, size_t n) { u8 *a = d; const u8 *b = s; if (a < b) { while (n--) *a++ = *b++; } else { a += n; b += n; while (n--) *--a = *--b; } return d; }
int memcmp(const void *a, const void *b, size_t n) { const u8 *x = a, *y = b; while (n--) { if (*x != *y) return *x - *y; x++; y++; } return 0; }
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (u8)*a - (u8)*b; }
int strncmp(const char *a, const char *b, size_t n) { while (n-- && *a && *a == *b) { a++; b++; } if ((int)n < 0) return 0; return (u8)*a - (u8)*b; }
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
char *strncpy(char *d, const char *s, size_t n) { size_t i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
char *strcat(char *d, const char *s) { char *r = d; while (*d) d++; while ((*d++ = *s++)) {} return r; }
char *strchr(const char *s, int c) { for (; *s; s++) if (*s == c) return (char*)s; return c == 0 ? (char*)s : 0; }
int toupper(int c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }
int tolower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
int isdigit(int c) { return c >= '0' && c <= '9'; }
int isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
int isspace(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

/* 64-bit helpers copied from kmain.c */
u64 __udivmoddi4(u64 a, u64 b, u64 *rem)
{
    u64 q = 0, r = a;
    if (!b) { if (rem) *rem = 0; return 0; }
    if (b >> 32 == 0) {
        u32 d = (u32)b;
        if ((a >> 32) == 0) { if (rem) *rem = (u32)a % d; return (u32)a / d; }
        u64 quot = 0, cur = 0;
        for (int i = 63; i >= 0; i--) { cur = (cur << 1) | ((a >> i) & 1); if (cur >= d) { cur -= d; quot |= (1ULL << i); } }
        if (rem) *rem = cur;
        return quot;
    }
    u64 s = 1;
    while (b <= r && !(b & (1ULL << 63))) { b <<= 1; s <<= 1; }
    while (s) { if (r >= b) { r -= b; q |= s; } b >>= 1; s >>= 1; }
    if (rem) *rem = r;
    return q;
}
u64 __udivdi3(u64 a, u64 b) { return __udivmoddi4(a, b, 0); }
u64 __umoddi3(u64 a, u64 b) { u64 r; __udivmoddi4(a, b, &r); return r; }
u64 __divmoddi4(s64 a, s64 b, s64 *rem)
{
    int negq = 0; u64 ua = a < 0 ? (negq ^= 1, (u64)(-a)) : (u64)a;
    u64 ub = b < 0 ? (negq ^= 1, (u64)(-b)) : (u64)b;
    u64 r = 0; u64 q = __udivmoddi4(ua, ub, &r);
    if (rem) *rem = (a < 0) ? -(s64)r : (s64)r;
    return negq ? -(s64)q : (s64)q;
}
s64 __divdi3(s64 a, s64 b) { return (s64)__divmoddi4(a, b, 0); }
s64 __moddi3(s64 a, s64 b) { s64 r; __divmoddi4(a, b, &r); return r; }

/* ---- the test entry ---- */
void test_main(void)
{
    serial_puts("== harness start ==\n");
    /* bootinfo block is pre-filled by the test driver at 0x600 */
    struct bootinfo *bi = (struct bootinfo*)0x600;
    video_init(bi);
    serial_puts("video ok\n");
    { extern char __bss_end[];   /* heap must not overlap the harness BSS */
      u32 hs = ((u32)__bss_end + 0xFFFu) & ~0xFFFu;
      heap_init(hs, 0x7E0000); }
    fs_init();
    serial_puts("fs ok: ");
    serial_printf("%d files\n", fs_count());
    for (int i = 0; i < fs_count(); i++) {
        struct fs_file *f = fs_entry(i);
        serial_printf("  file %s size %d\n", f->name, f->size);
    }
    msg_init();
    gui_init();
    extern int gui_headless; gui_headless = 1;
    extern void gui_repaint_all(void);
    gui_repaint_all();
    serial_puts("gui ok\n");
    /* Test parameters are written by the Unicorn driver at 0x9000:
     *   0x9000: char app[32]  (exe to run; empty = notepad.exe)
     *   0x9020: char script[2048]  lines of "<x> <y> <button>" clicks
     *   0x9A20: int  nclicks
     */
    const char *app = (const char*)0x9000;
    int ok = 1;
    if (app[0]) {
        ok = pe_run_file(app);
        serial_printf("pe_run_file -> %d\n", ok);
    }
    int total_slices = 24;
    int *nclicks = (int*)0x9A20;
    int clicks_done = 0;
    for (int i = 0; i < total_slices; i++) {
        harness_ticks += 10;
        gui_check_timers();
        if (pe_active()) pe_run_slice();
        gui_input_pump();
        gui_cursor_tick();
        if (i >= 4 && clicks_done < *nclicks) {
            int *c = (int*)(0x9020 + clicks_done * 12);
            extern int mouse_x, mouse_y, mouse_buttons;
            mouse_x = c[0]; mouse_y = c[1]; mouse_buttons = c[2] & 3;
            gui_input_pump();
            gui_cursor_tick();
            for (int k = 0; k < 6; k++) { harness_ticks += 10; gui_check_timers(); if (pe_active()) pe_run_slice(); gui_input_pump(); }
            mouse_buttons = 0;
            gui_input_pump();
            for (int k = 0; k < 10; k++) { harness_ticks += 10; gui_check_timers(); if (pe_active()) pe_run_slice(); gui_input_pump(); }
            clicks_done++;
        }
    }
    serial_printf("clicks done=%d\n", clicks_done);
    serial_printf("app done, active=%d\n", pe_active());
    serial_puts("== harness done ==\n");
    for (;;) {}
}
