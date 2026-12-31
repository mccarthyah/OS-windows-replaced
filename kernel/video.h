#ifndef VIDEO_H
#define VIDEO_H
#include "types.h"

typedef struct { u8 r,g,b; } rgb_t;
#define RGB(r,g,b) ((rgb_t){r,g,b})

extern u32 *v_fb;           /* framebuffer (32bpp pixels) */
extern u32 v_width, v_height, v_pitch_px;
void video_init(struct bootinfo *bi);
void video_fill(u32 x, u32 y, u32 w, u32 h, u32 color);
void video_pixel(u32 x, u32 y, u32 color);
u32  video_getpixel(u32 x, u32 y);
void video_blit(u32 x, u32 y, u32 w, u32 h, const u32 *src, u32 srcpitch);
void video_flip(void);
u32  rgb(u8 r, u8 g, u8 b);
void video_scroll(u32 lines);

/* console text output */
void con_clear(void);
void con_putc(char c);
void con_puts(const char *s);
void con_printf(const char *fmt, ...);
void con_setcolor(u32 fg, u32 bg);
#endif
