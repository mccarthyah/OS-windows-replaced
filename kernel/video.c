#include "types.h"
#include "video.h"
#include "font8x8.h"
#include "serial.h"

u32 *v_fb = 0;
u32 v_width = 640, v_height = 480, v_pitch_px = 640;
static u32 v_bpp = 32;
static u32 backbuffer[1024*768];   /* soft shadow, used for scrolling/flip */
static int v_use_backbuffer = 0;

u32 rgb(u8 r, u8 g, u8 b) { return ((u32)r << 16) | ((u32)g << 8) | (u32)b; }

void video_init(struct bootinfo *bi)
{
    v_width = bi->width ? bi->width : 640;
    v_height = bi->height ? bi->height : 480;
    v_bpp = bi->bpp ? bi->bpp : 32;
    v_pitch_px = bi->pitch ? bi->pitch / (v_bpp/8) : v_width;
    if (bi->lfb_phys && (bi->pitch % 4) == 0 && v_bpp == 32) {
        v_fb = (u32*)bi->lfb_phys;
        v_use_backbuffer = 0;
    } else {
        /* no VBE: fall back to a software framebuffer (memory only) */
        v_fb = backbuffer;
        v_use_backbuffer = 1;
        v_bpp = 32;
        v_width = 640; v_height = 480; v_pitch_px = 640;
    }
    video_fill(0, 0, v_width, v_height, rgb(0x10,0x10,0x18));
}

void video_pixel(u32 x, u32 y, u32 color)
{
    if (x >= v_width || y >= v_height) return;
    v_fb[y * v_pitch_px + x] = color & 0xFFFFFF;
}

u32 video_getpixel(u32 x, u32 y)
{
    if (x >= v_width || y >= v_height) return 0;
    return v_fb[y * v_pitch_px + x] & 0xFFFFFF;
}

void video_fill(u32 x, u32 y, u32 w, u32 h, u32 color)
{
    color &= 0xFFFFFF;
    if (x >= v_width || y >= v_height) return;
    if (x + w > v_width) w = v_width - x;
    if (y + h > v_height) h = v_height - y;
    for (u32 j = 0; j < h; j++) {
        u32 *row = &v_fb[(y+j) * v_pitch_px + x];
        for (u32 i = 0; i < w; i++) row[i] = color;
    }
}

void video_blit(u32 x, u32 y, u32 w, u32 h, const u32 *src, u32 srcpitch)
{
    for (u32 j = 0; j < h; j++)
        for (u32 i = 0; i < w; i++)
            video_pixel(x+i, y+j, src[j*srcpitch+i]);
}

void video_flip(void) { /* direct framebuffer: nothing to do */ }

void video_scroll(u32 lines)
{
    if (lines >= v_height) { video_fill(0,0,v_width,v_height,rgb(0x10,0x10,0x18)); return; }
    for (u32 y = 0; y < v_height - lines; y++)
        for (u32 x = 0; x < v_width; x++)
            v_fb[y*v_pitch_px+x] = v_fb[(y+lines)*v_pitch_px+x];
    video_fill(0, v_height-lines, v_width, lines, rgb(0x10,0x10,0x18));
}

/* ---------------- console ---------------- */
static u32 con_x = 0, con_y = 0;
static u32 con_fg = 0xD0D0D0, con_bg = 0x101018;

void con_setcolor(u32 fg, u32 bg) { con_fg = fg; con_bg = bg; }

void con_clear(void)
{
    video_fill(0,0,v_width,v_height,con_bg);
    con_x = con_y = 0;
}

static void draw_glyph(u32 x, u32 y, char c, u32 fg, u32 bg, int scale)
{
    if ((unsigned char)c < 32 || (unsigned char)c > 126) c = '?';
    const unsigned char *g = font8x8_basic[(unsigned char)c - 32];
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 8; col++) {
            u32 color = (g[row] & (1 << col)) ? fg : bg;
            for (int sy = 0; sy < scale; sy++)
                for (int sx = 0; sx < scale; sx++)
                    video_pixel(x + col*scale + sx, y + row*scale + sy, color);
        }
}

void con_putc(char c)
{
    if (c == '\n') { con_x = 0; con_y += 10; }
    else if (c == '\r') con_x = 0;
    else if (c == '\t') con_x = (con_x + 32) & ~31u;
    else {
        draw_glyph(con_x, con_y, c, con_fg, con_bg, 1);
        con_x += 8;
        if (con_x + 8 > v_width) { con_x = 0; con_y += 10; }
    }
    if (con_y + 10 > v_height) { video_scroll(10); con_y -= 10; }
}

void con_puts(const char *s) { while (*s) con_putc(*s++); }

static void put_num(u32 v, int base, int width, char pad)
{
    char buf[32]; int n = 0;
    if (v == 0) buf[n++] = '0';
    while (v) { int d = v % base; buf[n++] = d < 10 ? '0'+d : 'a'+d-10; v /= base; }
    while (n < width) buf[n++] = pad;
    while (n) con_putc(buf[--n]);
}

void con_printf(const char *fmt, ...)
{
    u32 *args = (u32*)(&fmt) + 1;
    int ai = 0;
    for (; *fmt; fmt++) {
        if (*fmt != '%') { con_putc(*fmt); continue; }
        fmt++;
        char pad = ' '; int width = 0;
        if (*fmt == '0') { pad = '0'; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') { width = width*10 + (*fmt - '0'); fmt++; }
        switch (*fmt) {
        case 'd': put_num((u32)args[ai++], 10, width, pad); break;
        case 'u': put_num(args[ai++], 10, width, pad); break;
        case 'x': put_num(args[ai++], 16, width, pad); break;
        case 'p': con_putc('0'); con_putc('x'); put_num(args[ai++], 16, 8, '0'); break;
        case 's': con_puts((const char*)args[ai++]); break;
        case 'c': con_putc((char)args[ai++]); break;
        case '%': con_putc('%'); break;
        default: con_putc('%'); con_putc(*fmt); break;
        }
    }
}

void console_write(const char *s) { con_puts(s); }
