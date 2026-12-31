/* Win32 APIs needed by third-party Windows XP-era PE binaries.
 *
 * The bulk of this file is the Unicode (W) surface, GDI bitmap/DC objects,
 * resource access, CRT startup helpers and the registry/INI store that
 * winmine.exe exercises.  All entry points are stdcall unless noted (wsprintfW
 * is cdecl); the table in kernel/winapi_exports.c dispatches to them.
 */
#include "types.h"
#include "gui.h"
#include "video.h"
#include "fs.h"
#include "serial.h"
#include "pe.h"

#define WINAPI __attribute__((stdcall))
#define CDECL  __attribute__((cdecl))

typedef struct { s32 left, top, right, bottom; } RECT;

extern void *heap_alloc(size_t size);
extern u32 get_tick_count(void);
extern window_t *win_from_hwnd(u32 hwnd);
extern gdi_state_t *gdi_state(void);
extern int win_client_x(window_t *w);
extern int win_client_y(window_t *w);
extern void gui_repaint_all(void);
extern u32 gui_send_message(u32 hwnd, u32 msg, u32 wp, s32 lp);
extern int msg_post(u32 hwnd, u32 msg, u32 wp, s32 lp);
extern int msg_peek(wmsg_t *out, u32 hwnd, u32 min, u32 max, int remove);
extern u32 win32_find_export(const char *name);

/* ------------------------------------------------------------------ */
/* Unicode helpers                                                     */
/* ------------------------------------------------------------------ */
static int wlen(const u16 *s) { int n = 0; if (!s) return 0; while (s[n]) n++; return n; }

/* UTF-16 -> ASCII (winmine only uses the Latin-1 BMP range) */
static int w2a(const u16 *src, char *dst, int cap)
{
    int i = 0;
    if (!dst || cap <= 0) return 0;
    if (!src) { dst[0] = 0; return 0; }
    for (; src[i] && i < cap - 1; i++) dst[i] = (char)(src[i] < 0x80 ? src[i] : '?');
    dst[i] = 0;
    return i;
}

int WINAPI win32_lstrlenW(u32 s) { return wlen((const u16*)s); }
u32 WINAPI win32_lstrcpyW(u32 dst, u32 src)
{
    u16 *d = (u16*)dst; const u16 *s = (const u16*)src;
    if (!d) return 0;
    if (!s) { d[0] = 0; return dst; }
    int i = 0; for (; s[i]; i++) d[i] = s[i]; d[i] = 0;
    return dst;
}

/* ------------------------------------------------------------------ */
/* Resources                                                           */
/* ------------------------------------------------------------------ */
struct res_info { u8 *data; u32 size; u32 offset; };

/* Walk the resource directory of the loaded image; returns 1 and fills *out
 * with the raw bytes (plus the image-relative offset used as a handle). */
int pe_res_find(u32 type_id, u32 name_id, u8 **data, u32 *size, u32 *off)
{
    u32 rsrc_size = 0;
    u32 rsrc_rva = pe_resource_dir(&rsrc_size);
    u8 *img = pe_image_ptr();
    if (!rsrc_rva || !img) return 0;
    u8 *base = img + rsrc_rva;
    u32 off1 = 0, off2 = 0;

    /* level 1: type */
    u32 doff = 0;
    u16 named = *(u16*)(base + doff + 12), idc = *(u16*)(base + doff + 14);
    u16 cnt = named + idc;
    int found = 0;
    for (int i = 0; i < cnt; i++) {
        u32 id = *(u32*)(base + doff + 16 + i * 8);
        u32 e  = *(u32*)(base + doff + 16 + i * 8 + 4);
        if (!(id & 0x80000000) && (id & 0xFFFF) == type_id) {
            off1 = e & 0x7FFFFFFF; found = 1; break;
        }
    }
    if (!found) return 0;

    /* level 2: name/id */
    doff = off1;
    named = *(u16*)(base + doff + 12); idc = *(u16*)(base + doff + 14);
    cnt = named + idc; found = 0;
    for (int i = 0; i < cnt; i++) {
        u32 id = *(u32*)(base + doff + 16 + i * 8);
        u32 e  = *(u32*)(base + doff + 16 + i * 8 + 4);
        if (!(id & 0x80000000) && (id & 0xFFFF) == name_id) {
            off2 = e & 0x7FFFFFFF; found = 1; break;
        }
    }
    if (!found) return 0;

    /* level 3: language — take the first entry */
    doff = off2;
    cnt = *(u16*)(base + doff + 12) + *(u16*)(base + doff + 14);
    if (!cnt) return 0;
    u32 dataoff = *(u32*)(base + doff + 16 + 4);
    if (dataoff & 0x80000000) return 0;
    u32 drva = *(u32*)(base + dataoff);
    u32 dsz  = *(u32*)(base + dataoff + 4);
    if (!drva) return 0;
    if (data) *data = img + drva;
    if (size) *size = dsz;
    if (off) *off = drva;
    return 1;
}

void *WINAPI win32_FindResourceW(u32 inst, u32 name, u32 type)
{
    (void)inst;
    u32 off = 0;
    if (!pe_res_find(type, name, 0, 0, &off)) return 0;
    return (void*)(0x70000000u | off);
}
void *WINAPI win32_LoadResource(u32 inst, u32 res)
{
    (void)inst;
    return ((res & 0xF0000000u) == 0x70000000u) ? (void*)res : 0;
}
void *WINAPI win32_LockResource(u32 res)
{
    u8 *img = pe_image_ptr();
    if (!img || (res & 0xF0000000u) != 0x70000000u) return 0;
    return img + (res & 0x0FFFFFFFu);
}

int WINAPI win32_LoadStringW(u32 inst, u32 id, u32 buf, int max)
{
    (void)inst;
    u16 *out = (u16*)buf;
    if (!out || max <= 0) return 0;
    out[0] = 0;
    /* RT_STRING: block = id>>4 + 1, entry = id&15, entries are length-prefixed */
    u32 block = (id >> 4) + 1, idx = id & 15;
    u8 *data = 0; u32 size = 0;
    if (!pe_res_find(6, block, &data, &size, 0) || !data) return 0;
    u8 *p = data, *end = data + size;
    for (u32 i = 0; i < idx; i++) {
        if (p + 2 > end) return 0;
        u32 n = *(u16*)p; p += 2 + n * 2;
    }
    if (p + 2 > end) return 0;
    u32 n = *(u16*)p; p += 2;
    if (p + n * 2 > end) n = (u32)((end - p) / 2);
    if (n > (u32)(max - 1)) n = (u32)(max - 1);
    for (u32 i = 0; i < n; i++) out[i] = *(u16*)(p + i * 2);
    out[n] = 0;
    return (int)n;
}

/* ------------------------------------------------------------------ */
/* GDI objects: memory DCs and bitmaps                                 */
/* ------------------------------------------------------------------ */
/* The legacy GDI handles (brushes/pens) are colour-tagged 32-bit values
 * understood by win32.c.  Bitmaps and memory DCs need real state, so they
 * get indices into small pools flagged by a distinct tag. */
#define HBMP_TAG 0x08000000u
#define HDC_TAG  0x06000000u
#define MAX_GBMP 64
#define MAX_GDC  16

typedef struct { int used; int w, h; u32 *px; } gbmp_t;
typedef struct { int used; u32 sel_bmp; } gdc_t;
static gbmp_t gbmps[MAX_GBMP];
static gdc_t  gdcs[MAX_GDC];

gbmp_t *gdi_bmp_from_handle(u32 h)
{
    if ((h & 0xFF000000u) == HBMP_TAG) {
        u32 i = h & 0xFFFFFF;
        if (i < MAX_GBMP && gbmps[i].used) return &gbmps[i];
    }
    return 0;
}
static gdc_t *dc_from_handle(u32 h)
{
    if ((h & 0xFF000000u) == HDC_TAG) {
        u32 i = h & 0xFFFFFF;
        if (i < MAX_GDC && gdcs[i].used) return &gdcs[i];
    }
    return 0;
}

void *WINAPI win32_CreateCompatibleDC(u32 hdc)
{
    (void)hdc;
    for (int i = 0; i < MAX_GDC; i++)
        if (!gdcs[i].used) {
            gdcs[i].used = 1; gdcs[i].sel_bmp = 0;
            return (void*)(HDC_TAG | (u32)i);
        }
    return 0;
}

u32 WINAPI win32_DeleteDC(u32 hdc)
{
    gdc_t *d = dc_from_handle(hdc);
    if (d) d->used = 0;
    return 1;
}

void *WINAPI win32_CreateCompatibleBitmap(u32 hdc, int w, int h)
{
    (void)hdc;
    if (w <= 0) w = 1;
    if (h <= 0) h = 1;
    for (int i = 0; i < MAX_GBMP; i++)
        if (!gbmps[i].used) {
            u32 *px = (u32*)heap_alloc((u32)((u32)w * (u32)h * 4));
            if (!px) return 0;   /* heap exhausted: the app paints nothing */
            gbmps[i].used = 1; gbmps[i].w = w; gbmps[i].h = h; gbmps[i].px = px;
            return (void*)(HBMP_TAG | (u32)i);
        }
    return 0;
}

/* Release every GDI object owned by the app that is being torn down.
 *
 * The GUI destroys an app's windows but nothing ever freed its memory DCs and
 * bitmaps (msvcrt's exit path does not run winmine's cleanup, and our bump
 * allocator cannot reclaim the pixels anyway).  winmine creates 16 memory DCs
 * - one per sprite sheet - at startup, so a second launch found the 16-slot DC
 * pool empty: CreateCompatibleDC returned 0, every SelectObject/BitBlt went
 * nowhere, and the window painted its header (SetDIBitsToDevice straight to
 * the screen) but an empty playfield.  Called from pe_run_file before an app
 * is replaced and when an app exits. */
void gdi_release_app_objects(void)
{
    for (int i = 0; i < MAX_GDC; i++) { gdcs[i].used = 0; gdcs[i].sel_bmp = 0; }
    for (int i = 0; i < MAX_GBMP; i++) {
        if (gbmps[i].used) { gbmps[i].used = 0; gbmps[i].w = gbmps[i].h = 0; gbmps[i].px = 0; }
    }
}

u32 WINAPI win32_DeleteObject(u32 obj)
{
    gbmp_t *b = gdi_bmp_from_handle(obj);
    if (b) { b->used = 0; b->px = 0; }
    return 1;
}

u32 WINAPI win32_SelectObject(u32 hdc, u32 obj)
{
    gdc_t *d = dc_from_handle(hdc);
    if (d) {
        u32 old = d->sel_bmp;
        if (gdi_bmp_from_handle(obj)) d->sel_bmp = obj;
        return old;
    }
    gdi_state_t *s = gdi_state();
    if ((obj & 0xFF000000u) == 0x02000000u) { u32 o = s->brush_color; s->brush_color = obj & 0xFFFFFF; return o; }
    if ((obj & 0xFF000000u) == 0x04000000u) { u32 o = s->pen_color; s->pen_color = obj & 0xFFFFFF; return o; }
    return obj;
}

static inline void spx(int x, int y, u32 c)
{
    gdi_state_t *s = gdi_state();
    x += s->org_x; y += s->org_y;
    if (x < 0 || y < 0 || x >= (int)v_width || y >= (int)v_height) return;
    video_pixel((u32)x, (u32)y, c & 0xFFFFFF);
}

/* SetDIBitsToDevice: copy scanlines from a device-independent bitmap into the
 * DC's selected bitmap (memory DC) or straight onto the screen. */
u32 WINAPI win32_SetDIBitsToDevice(u32 hdc, int xDest, int yDest, u32 w, u32 h,
                                   u32 xSrc, u32 ySrc, u32 startScan, u32 lines,
                                   u32 bits, u32 bmi, u32 colorUse)
{
    (void)xSrc; (void)ySrc; (void)colorUse;
    if (!bits || !bmi) return 0;
    const u8 *dib = (const u8*)bits;
    const u8 *bi = (const u8*)bmi;
    int bw = *(const s32*)(bi + 4);
    int bh = *(const s32*)(bi + 8);
    u16 bpp = *(const u16*)(bi + 14);
    int top_down = bh < 0;
    if (bh < 0) bh = -bh;
    u32 clr_used = *(const u32*)(bi + 32);
    if (!clr_used) clr_used = bpp <= 8 ? (1u << bpp) : 0;
    u32 hdr_size = *(const u32*)bi;
    if (hdr_size < 40) hdr_size = 40;
    const u8 *pal = bi + hdr_size;
    u32 stride = ((u32)bw * bpp + 31) / 32 * 4;
    gdc_t *dc = dc_from_handle(hdc);
    gbmp_t *dst = dc ? gdi_bmp_from_handle(dc->sel_bmp) : 0;
    /* Scanline addressing: a bottom-up DIB stores its last (bottom) row
     * first, and lpBits may already point at a sub-block of a larger sheet
     * (winmine's 16x256 sprite sheets).  StartScan counts from the bottom
     * for bottom-up DIBs, and destination row j (top-down) therefore reads
     * source row (lines-1-j) of the block. */
    for (u32 j = 0; j < lines; j++) {
        u32 idx = top_down ? (startScan + j) : (startScan + (lines - 1 - j));
        const u8 *rp = dib + idx * stride;
        for (u32 i = 0; i < w; i++) {
            u32 c = 0;
            if (bpp == 32) {
                u32 v = ((const u32*)rp)[i];
                c = ((v & 0xFF) << 16) | (v & 0xFF00) | ((v >> 16) & 0xFF);
            } else if (bpp == 24) {
                const u8 *p = rp + i * 3;
                c = ((u32)p[2] << 16) | ((u32)p[1] << 8) | p[0];
            } else if (bpp == 16) {
                u32 v = ((const u16*)rp)[i];
                u32 r = ((v >> 10) & 31) * 255 / 31, g = ((v >> 5) & 31) * 255 / 31, b = (v & 31) * 255 / 31;
                c = (r << 16) | (g << 8) | b;
            } else if (bpp == 8 || bpp == 4 || bpp == 1) {
                u32 idx;
                if (bpp == 8) idx = rp[i];
                else if (bpp == 4) idx = (i & 1) ? (rp[i >> 1] & 15) : (rp[i >> 1] >> 4);
                else idx = (rp[i >> 3] >> (7 - (i & 7))) & 1;
                if (idx < clr_used) {
                    const u8 *e = pal + idx * 4;
                    c = ((u32)e[2] << 16) | ((u32)e[1] << 8) | e[0];
                }
            }
            int dx = xDest + (int)i, dy = yDest + (int)j;
            if (dst && dst->px) {
                if (dx >= 0 && dy >= 0 && dx < dst->w && dy < dst->h)
                    dst->px[dy * dst->w + dx] = c;
            } else {
                spx(dx, dy, c);
            }
        }
    }
    return lines;
}

u32 WINAPI win32_BitBlt(u32 dst, int x, int y, int w, int h, u32 src, int sx, int sy, u32 rop)
{
    (void)rop;
    gdc_t *sdc = dc_from_handle(src), *ddc = dc_from_handle(dst);
    gbmp_t *sb = sdc ? gdi_bmp_from_handle(sdc->sel_bmp) : 0;
    gbmp_t *db = ddc ? gdi_bmp_from_handle(ddc->sel_bmp) : 0;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            u32 c;
            if (sb && sb->px) {
                int rx = sx + i, ry = sy + j;
                if (rx < 0 || ry < 0 || rx >= sb->w || ry >= sb->h) continue;
                c = sb->px[ry * sb->w + rx];
            } else {
                c = video_getpixel((u32)(sx + i), (u32)(sy + j));
            }
            if (db && db->px) {
                int dx = x + i, dy = y + j;
                if (dx >= 0 && dy >= 0 && dx < db->w && dy < db->h)
                    db->px[dy * db->w + dx] = c;
            } else {
                spx(x + i, y + j, c);
            }
        }
    return 1;
}

u32 WINAPI win32_SetROP2(u32 hdc, int mode) { (void)hdc; (void)mode; return 1; }
int WINAPI win32_GetDeviceCaps(u32 hdc, int idx)
{
    (void)hdc;
    switch (idx) {
    case 8: return (int)v_width;          /* HORZRES */
    case 10: return (int)v_height;        /* VERTRES */
    case 12: return 32;                   /* BITSPIXEL */
    case 14: return 1;                    /* PLANES */
    case 24: return -1;                   /* NUMCOLORS: -1 for >8bpp */
    case 88: return 96;                   /* LOGPIXELSX */
    case 90: return 96;                   /* LOGPIXELSY */
    case 104: return 32;                  /* COLORMGMTCAPS */
    }
    return 0;
}
u32 WINAPI win32_GetLayout(u32 hdc) { (void)hdc; return 0; }
u32 WINAPI win32_SetLayout(u32 hdc, u32 layout) { (void)hdc; (void)layout; return 0; }

/* ------------------------------------------------------------------ */
/* Window classes and windows (Unicode)                                */
/* ------------------------------------------------------------------ */
extern void *WINAPI win32_CreateWindowExA(u32 ex, u32 cls, u32 title, u32 style, int x, int y, int w, int h, u32 parent, u32 menu, u32 inst, u32 param);
extern u32 WINAPI win32_DefWindowProcA(u32 hwnd, u32 msg, u32 w, s32 l);
extern const char *win32_class_name_for_atom(u32 atom);
extern u32 win32_register_class_impl(u32 proc, const char *name);

u16 WINAPI win32_RegisterClassW(u32 wc)
{
    const u16 *name = *(const u16* const*)(wc + 36);
    char aname[64];
    w2a(name, aname, sizeof(aname));
    u32 proc = *(const u32*)(wc + 4);
    return (u16)win32_register_class_impl(proc, aname);
}

u32 WINAPI win32_CreateWindowExW(u32 ex, u32 cls, u32 title, u32 style, int x, int y, int w, int h,
                                 u32 parent, u32 menu, u32 inst, u32 param)
{
    char acls[64], atitle[160];
    if (cls && cls < 0x10000) {
        const char *nm = win32_class_name_for_atom(cls);
        strncpy(acls, nm ? nm : "Minesweeper", sizeof(acls) - 1);
        acls[sizeof(acls) - 1] = 0;
    } else {
        w2a((const u16*)cls, acls, sizeof(acls));
    }
    w2a((const u16*)title, atitle, sizeof(atitle));
    return (u32)win32_CreateWindowExA(ex, (u32)acls, (u32)atitle, style, x, y, w, h, parent, menu, inst, param);
}

u32 WINAPI win32_DefWindowProcW(u32 hwnd, u32 msg, u32 w, s32 l)
{
    return win32_DefWindowProcA(hwnd, msg, w, l);
}

int WINAPI win32_MessageBoxW(u32 hwnd, u32 text, u32 cap, u32 type)
{
    char t[256], c[128];
    w2a((const u16*)text, t, sizeof(t));
    w2a((const u16*)cap, c, sizeof(c));
    extern u32 WINAPI win32_MessageBoxA(u32, u32, u32, u32);
    return (int)win32_MessageBoxA(hwnd, (u32)t, (u32)c, type);
}

u32 WINAPI win32_LoadIconW(u32 inst, u32 name) { (void)inst; (void)name; return 0x200; }
u32 WINAPI win32_LoadCursorW(u32 inst, u32 name) { (void)inst; (void)name; return 0x100; }
u32 WINAPI win32_LoadMenuW(u32 inst, u32 name) { (void)inst; return 0x300 + (name & 0xFFF); }
u32 WINAPI win32_LoadAcceleratorsW(u32 inst, u32 name) { (void)inst; return 0x400 + (name & 0xFFF); }
int WINAPI win32_TranslateAcceleratorW(u32 hwnd, u32 accel, u32 msg) { (void)hwnd; (void)accel; (void)msg; return 0; }

int WINAPI win32_GetMessageW(u32 msg, u32 hwnd, u32 min, u32 max)
{
    wmsg_t m;
    if (!msg_peek(&m, hwnd, min, max, 1)) return 0;
    if (msg) {
        u32 *p = (u32*)msg;
        p[0] = m.hwnd; p[1] = m.message; p[2] = m.wParam; p[3] = (u32)m.lParam;
        p[4] = m.time; p[5] = (u32)m.x; p[6] = (u32)m.y;
    }
    extern u32 gui_msg_hwnd;
    gui_msg_hwnd = m.hwnd;
    if (m.message == WM_QUIT) return 0;
    return 1;
}
int WINAPI win32_PeekMessageW(u32 msg, u32 hwnd, u32 min, u32 max, u32 remove)
{
    wmsg_t m;
    if (!msg_peek(&m, hwnd, min, max, (int)remove)) return 0;
    if (msg) {
        u32 *p = (u32*)msg;
        p[0] = m.hwnd; p[1] = m.message; p[2] = m.wParam; p[3] = (u32)m.lParam;
        p[4] = m.time; p[5] = (u32)m.x; p[6] = (u32)m.y;
    }
    extern u32 gui_msg_hwnd;
    gui_msg_hwnd = m.hwnd;
    return 1;
}
u32 WINAPI win32_DispatchMessageW(u32 msg)
{
    extern u32 gui_msg_hwnd;
    window_t *w = win_from_hwnd(gui_msg_hwnd);
    if (!w || !w->proc || !msg) return 0;
    const u32 *p = (const u32*)msg;
    return gui_send_message(w->hwnd, p[1], p[2], (s32)p[3]);
}

int WINAPI win32_PostMessageW(u32 hwnd, u32 msg, u32 w, s32 l)
{
    return msg_post(hwnd, msg, w, l);
}
u32 WINAPI win32_SendMessageW(u32 hwnd, u32 msg, u32 w, s32 l)
{
    return gui_send_message(hwnd, msg, w, l);
}

/* ---- dialog helpers (child controls of a dialog are regular windows) ---- */
u32 WINAPI win32_GetDlgItem(u32 dlg, int id)
{
    window_t *p = win_from_hwnd(dlg);
    if (!p) return 0;
    for (window_t *c = p->child; c; c = c->sibling)
        if (c->used && c->id == id) return c->hwnd;
    return 0;
}
int WINAPI win32_SetDlgItemTextW(u32 dlg, int id, u32 text)
{
    u32 h = win32_GetDlgItem(dlg, id);
    window_t *w = win_from_hwnd(h);
    if (!w) return 0;
    char tmp[256];
    w2a((const u16*)text, tmp, sizeof(tmp));
    strncpy(w->title, tmp, sizeof(w->title) - 1);
    w->title[sizeof(w->title) - 1] = 0;
    if (w->text) {
        strncpy(w->text, tmp, (size_t)(w->text_cap - 1));
        w->text[w->text_cap - 1] = 0;
        w->text_len = (int)strlen(w->text);
    }
    gui_repaint_all();
    return 1;
}
u32 WINAPI win32_GetDlgItemTextW(u32 dlg, int id, u32 buf, int max)
{
    u32 h = win32_GetDlgItem(dlg, id);
    window_t *w = win_from_hwnd(h);
    u16 *out = (u16*)buf;
    if (!w || !out || max <= 0) return 0;
    const char *src = w->text ? w->text : w->title;
    int i = 0;
    for (; src[i] && i < max - 1; i++) out[i] = (u8)src[i];
    out[i] = 0;
    return (u32)i;
}
int WINAPI win32_SetDlgItemInt(u32 dlg, int id, u32 val, int sign)
{
    u16 tmp[16];
    int n = 0;
    s32 v = (s32)val;
    int neg = sign && v < 0;
    u32 uv = neg ? (u32)(-v) : val;
    char tmp2[16];
    if (!uv) tmp2[n++] = '0';
    while (uv) { tmp2[n++] = (char)('0' + (uv % 10)); uv /= 10; }
    if (neg) tmp2[n++] = '-';
    int i = 0;
    while (n--) tmp[i++] = (u16)(u8)tmp2[n];
    tmp[i] = 0;
    return win32_SetDlgItemTextW(dlg, id, (u32)tmp);
}
u32 WINAPI win32_GetDlgItemInt(u32 dlg, int id, u32 ok, int sign)
{
    u16 tmp[32];
    u32 n = win32_GetDlgItemTextW(dlg, id, (u32)tmp, 32);
    if (ok) *(u32*)ok = 0;
    if (!n) return 0;
    int v = 0, i = 0, neg = 0;
    while (i < (int)n && tmp[i] == ' ') i++;
    if (i < (int)n && tmp[i] == '-' && sign) { neg = 1; i++; }
    int any = 0;
    for (; i < (int)n; i++) {
        if (tmp[i] < '0' || tmp[i] > '9') break;
        v = v * 10 + (tmp[i] - '0'); any = 1;
    }
    if (!any) return 0;
    if (ok) *(u32*)ok = 1;
    return neg ? (u32)(-v) : (u32)v;
}
int WINAPI win32_DialogBoxParamW(u32 inst, u32 tmpl, u32 parent, u32 proc, u32 param)
{
    (void)inst; (void)tmpl; (void)parent; (void)proc; (void)param;
    return 0;
}
int WINAPI win32_EndDialog(u32 dlg, int result) { (void)dlg; (void)result; return 1; }

int WINAPI win32_GetMenuItemRect(u32 hwnd, u32 menu, u32 item, u32 rect)
{
    (void)hwnd; (void)menu; (void)item; (void)rect;
    return 0;
}
int WINAPI win32_MapWindowPoints(u32 from, u32 to, u32 pts, u32 n)
{
    (void)from; (void)to; (void)pts; (void)n;
    return 0;
}
int WINAPI win32_PtInRect(u32 rect, u32 x, u32 y)
{
    if (!rect) return 0;
    const RECT *r = (const RECT*)rect;
    return (s32)x >= r->left && (s32)x < r->right && (s32)y >= r->top && (s32)y < r->bottom;
}
int WINAPI win32_SetRect(u32 rect, int l, int t, int r, int b)
{
    if (!rect) return 0;
    RECT *rc = (RECT*)rect;
    rc->left = l; rc->top = t; rc->right = r; rc->bottom = b;
    return 1;
}
int WINAPI win32_ShellAboutW(u32 hwnd, u32 app, u32 other, u32 icon)
{
    (void)hwnd; (void)app; (void)other; (void)icon;
    return 1;
}
int WINAPI win32_WinHelpW(u32 hwnd, u32 file, u32 cmd, u32 param)
{
    (void)hwnd; (void)file; (void)cmd; (void)param;
    return 1;
}
int WINAPI win32_SetMenu(u32 hwnd, u32 menu) { (void)hwnd; (void)menu; return 1; }
u32 WINAPI win32_CheckMenuItem(u32 menu, u32 id, u32 check) { (void)menu; (void)id; (void)check; return 0; }

/* ------------------------------------------------------------------ */
/* wsprintfW (cdecl, variadic)                                         */
/* ------------------------------------------------------------------ */
/* For a cdecl call the interpreter leaves ESP pointing at the return
 * address, so the variadic arguments start at [esp+12]. */
extern struct vmctx *vm_current;
static u32 varg(int idx)
{
    if (!vm_current) return 0;
    u32 sp = vm_current->reg[4 /* ESP */];
    return *(u32*)(sp + 4 + (2 + idx) * 4);
}

static void wputs(u16 *out, int *o, const u16 *s)
{
    if (!s) { out[(*o)++] = '?'; return; }
    while (*s) out[(*o)++] = *s++;
}

int CDECL win32_wsprintfW(u32 buf, u32 fmt)
{
    u16 *out = (u16*)buf;
    const u16 *f = (const u16*)fmt;
    if (!out) return 0;
    if (!f) { out[0] = 0; return 0; }
    int o = 0, a = 0;
    for (int i = 0; f[i]; i++) {
        if (f[i] != '%') { out[o++] = f[i]; continue; }
        i++;
        if (!f[i]) break;
        if (f[i] == '%') { out[o++] = '%'; continue; }
        int width = 0, zero = 0, left = 0;
        if (f[i] == '-') { left = 1; i++; }
        if (f[i] == '0') { zero = 1; i++; }
        while (f[i] >= '0' && f[i] <= '9') { width = width * 10 + (f[i] - '0'); i++; }
        /* skip length modifiers */
        while (f[i] == 'l' || f[i] == 'h' || f[i] == 'w') i++;
        char spec = (char)f[i];
        if (spec == 'd' || spec == 'i' || spec == 'u' || spec == 'x' || spec == 'X' || spec == 'c') {
            u32 v = varg(a++);
            char tmp[32]; int n = 0;
            if (spec == 'c') tmp[n++] = (char)v;
            else {
                int base = (spec == 'x' || spec == 'X') ? 16 : 10;
                s32 sv = (s32)v;
                int neg = (spec == 'd' || spec == 'i') && sv < 0;
                u32 uv = neg ? (u32)(-sv) : v;
                if (!uv) tmp[n++] = '0';
                while (uv) {
                    u32 d = uv % (u32)base;
                    tmp[n++] = (char)(d < 10 ? '0' + d : (spec == 'X' ? 'A' : 'a') + d - 10);
                    uv /= (u32)base;
                }
                if (neg) tmp[n++] = '-';
            }
            if (!left) for (int k = n; k < width; k++) out[o++] = (u16)(zero ? '0' : ' ');
            for (int k = n - 1; k >= 0; k--) out[o++] = (u16)(u8)tmp[k];
            if (left) for (int k = n; k < width; k++) out[o++] = ' ';
        } else if (spec == 's') {
            const u16 *s = (const u16*)varg(a++);
            if (!s) s = (const u16*)(const void*)"";
            int len = wlen(s);
            if (!left) for (int k = len; k < width; k++) out[o++] = ' ';
            wputs(out, &o, s);
            if (left) for (int k = len; k < width; k++) out[o++] = ' ';
        } else {
            out[o++] = (u16)spec;
        }
    }
    out[o] = 0;
    return o;
}

/* ------------------------------------------------------------------ */
/* Registry + profile strings (winmine keeps its settings here)        */
/* ------------------------------------------------------------------ */
/* A tiny key/value store: the settings winmine saves are the only thing
 * this OS has to persist, and the app re-reads them on every start. */
#define HKCU_FAKE 0x80000001u
#define MAX_REGVALS 24
typedef struct { int used; char name[64]; u32 type; u32 val; } regval_t;
static regval_t regvals[MAX_REGVALS];

static regval_t *reg_find(const char *name)
{
    if (!name) return 0;
    for (int i = 0; i < MAX_REGVALS; i++)
        if (regvals[i].used && !strcmp(regvals[i].name, name)) return &regvals[i];
    return 0;
}

u32 WINAPI win32_RegOpenKeyExA(u32 hkey, u32 sub, u32 opt, u32 sam, u32 out)
{
    (void)hkey; (void)sub; (void)opt; (void)sam;
    if (out) *(u32*)out = HKCU_FAKE;
    return 0;
}
u32 WINAPI win32_RegCreateKeyExW(u32 hkey, u32 sub, u32 res, u32 cls, u32 opt, u32 sam, u32 sec, u32 out, u32 disp)
{
    (void)hkey; (void)sub; (void)res; (void)cls; (void)opt; (void)sam; (void)sec;
    if (out) *(u32*)out = HKCU_FAKE;
    if (disp) *(u32*)disp = 1;
    return 0;
}
u32 WINAPI win32_RegQueryValueExA(u32 hkey, u32 name, u32 res, u32 type, u32 data, u32 cb)
{
    (void)hkey; (void)res;
    /* ANSI entry points are used with an ANSI value name */
    char aname[64];
    if (name) {
        const char *s = (const char*)name;
        int i = 0; for (; s[i] && i < 63; i++) aname[i] = s[i];
        aname[i] = 0;
    } else aname[0] = 0;
    regval_t *rv = reg_find(aname);
    if (!rv) return 2;   /* ERROR_FILE_NOT_FOUND */
    if (type) *(u32*)type = rv->type;
    if (data && cb) {
        if (rv->type == 1 || rv->type == 2) {   /* REG_SZ / REG_EXPAND_SZ */
            int n = 0;
            const char *src = (const char*)&rv->val;
            /* stored strings live in a small side buffer */
            (void)src;
            n = 0;
        } else {
            if (*(u32*)cb >= 4) { *(u32*)data = rv->val; *(u32*)cb = 4; }
        }
    }
    return 0;
}
u32 WINAPI win32_RegQueryValueExW(u32 hkey, u32 name, u32 res, u32 type, u32 data, u32 cb)
{
    (void)hkey; (void)res;
    char aname[64];
    w2a((const u16*)name, aname, sizeof(aname));
    regval_t *rv = reg_find(aname);
    if (!rv) return 2;
    if (type) *(u32*)type = rv->type;
    if (data && cb) {
        u32 want = *(u32*)cb;
        if (rv->type == 4 && want >= 4) {     /* REG_DWORD */
            *(u32*)data = rv->val;
            *(u32*)cb = 4;
        } else if (rv->type == 1 || rv->type == 2) {
            /* REG_SZ: the stored value is a NUL-terminated wide string */
            u16 *out = (u16*)data;
            u32 n = (u32)rv->val;             /* index into the string pool */
            const u16 *src = (const u16*)(0 + n);
            (void)src; (void)out;
        }
    }
    return 0;
}
u32 WINAPI win32_RegSetValueExW(u32 hkey, u32 name, u32 res, u32 type, u32 data, u32 cb)
{
    (void)hkey; (void)res;
    char aname[64];
    w2a((const u16*)name, aname, sizeof(aname));
    regval_t *rv = reg_find(aname);
    if (!rv) {
        for (int i = 0; i < MAX_REGVALS; i++)
            if (!regvals[i].used) {
                rv = &regvals[i];
                rv->used = 1;
                strncpy(rv->name, aname, sizeof(rv->name) - 1);
                rv->name[sizeof(rv->name) - 1] = 0;
                break;
            }
    }
    if (!rv) return 1;
    rv->type = type;
    if (type == 4 && data) rv->val = *(u32*)data;
    else if ((type == 1 || type == 2) && data) {
        /* store a pointer to a heap copy of the wide string */
        u32 n = cb ? cb : (u32)(wlen((const u16*)data) + 1) * 2;
        u16 *copy = (u16*)heap_alloc(n + 2);
        if (copy) { memcpy(copy, (const void*)data, n); copy[n / 2] = 0; rv->val = (u32)copy; }
    } else rv->val = data;
    return 0;
}
u32 WINAPI win32_RegCloseKey(u32 hkey) { (void)hkey; return 0; }

u32 WINAPI win32_GetPrivateProfileStringW(u32 app, u32 key, u32 def, u32 buf, u32 n, u32 file)
{
    (void)app; (void)file;
    u16 *out = (u16*)buf;
    if (!out || !n) return 0;
    /* the profile API and the registry are the same store for us */
    char aname[64];
    w2a((const u16*)key, aname, sizeof(aname));
    regval_t *rv = reg_find(aname);
    if (rv && (rv->type == 1 || rv->type == 2) && rv->val) {
        const u16 *src = (const u16*)rv->val;
        u32 i = 0;
        for (; src[i] && i < n - 1; i++) out[i] = src[i];
        out[i] = 0;
        return i;
    }
    if (def) {
        const u16 *d = (const u16*)def;
        u32 i = 0;
        for (; d[i] && i < n - 1; i++) out[i] = d[i];
        out[i] = 0;
        return i;
    }
    out[0] = 0;
    return 0;
}
int WINAPI win32_GetPrivateProfileIntW(u32 app, u32 key, int def, u32 file)
{
    /* Check the stored (registry) value first, then fall back to the default. */
    char aname[64];
    w2a((const u16*)key, aname, sizeof(aname));
    regval_t *rv = reg_find(aname);
    if (rv && rv->type == 4) return (int)rv->val;
    if (rv && (rv->type == 1 || rv->type == 2) && rv->val) {
        const u16 *s = (const u16*)rv->val;
        int v = 0, any = 0;
        for (int i = 0; s[i]; i++) {
            if (s[i] >= '0' && s[i] <= '9') { v = v * 10 + (s[i] - '0'); any = 1; }
            else break;
        }
        if (any) return v;
    }
    (void)app; (void)file;
    return def;
}

/* Winmine defaults for a first run (no saved settings yet). */
void reg_seed_defaults(void)
{
    static const struct { const char *name; u32 val; } seeds[] = {
        { "Color", 1 }, { "Sound", 1 }, { "Mark", 1 }, { "Tick", 0 },
        { "Difficulty", 0 }, { "Height", 9 }, { "Width", 9 }, { "Mines", 10 },
        { "Xpos", 80 }, { "Ypos", 80 }, { "Menu", 1 }, { "Time1", 999 },
        { "Time2", 999 }, { "Time3", 999 },
    };
    for (unsigned i = 0; i < sizeof(seeds) / sizeof(seeds[0]); i++) {
        if (reg_find(seeds[i].name)) continue;
        for (int k = 0; k < MAX_REGVALS; k++)
            if (!regvals[k].used) {
                regvals[k].used = 1;
                strcpy(regvals[k].name, seeds[i].name);
                regvals[k].type = 4;
                regvals[k].val = seeds[i].val;
                break;
            }
    }
}

/* ------------------------------------------------------------------ */
/* Kernel32 extra entry points                                         */
/* ------------------------------------------------------------------ */
u32 WINAPI win32_GetModuleFileNameA(u32 inst, u32 buf, u32 n)
{
    (void)inst;
    const char *name = "winmine.exe";
    char *d = (char*)buf;
    if (!d || !n) return 0;
    u32 i = 0;
    for (; name[i] && i < n - 1; i++) d[i] = name[i];
    d[i] = 0;
    return i;
}
void WINAPI win32_GetStartupInfoA(u32 si)
{
    if (si) { memset((void*)si, 0, 0x44); *(u32*)si = 0x44; }
}
void WINAPI win32_OutputDebugStringA(u32 s)
{
    if (s) serial_printf("[app] %s\n", (const char*)s);
}

/* ------------------------------------------------------------------ */
/* msvcrt CRT startup helpers                                          */
/* ------------------------------------------------------------------ */
static u32 fmode_val = 0, commode_val = 0;
extern char win32_acmdln_str[];
static char *acmdln_buf = win32_acmdln_str;

u32 CDECL win32__controlfp(u32 newc, u32 mask) { (void)newc; (void)mask; return 0x9001Fu; }
void CDECL win32___set_app_type(u32 t) { (void)t; }
u32 CDECL win32___p__fmode(void) { return (u32)&fmode_val; }
u32 CDECL win32___p__commode(void) { return (u32)&commode_val; }
void CDECL win32__adjust_fdiv(void) {}
void CDECL win32___setusermatherr(u32 f) { (void)f; }
void CDECL win32__initterm(u32 a, u32 b)
{
    /* Call every non-null pointer in the initialiser range [a, b). */
    if (!a || !b || b <= a) return;
    u32 *p = (u32*)a, *e = (u32*)b;
    for (int i = 0; &p[i] < e && i < 64; i++) {
        u32 fn = p[i];
        if (!fn) continue;
        struct vmctx saved = *vm_current;
        u32 sp = (saved.reg[4] - 16) & ~3u;
        *(u32*)(sp) = 0x0FFFFFF0u;
        vm_current->reg[4] = sp;
        vm_current->eip = fn;
        extern int pe_run_nested_until(u32 stop);
        pe_run_nested_until(0x0FFFFFF0u);
        *vm_current = saved;
    }
}
void CDECL win32___getmainargs(u32 argc, u32 argv, u32 env, int glob, u32 start)
{
    static u32 my_argc = 1;
    static char *my_argv[2] = { 0, 0 };
    my_argv[0] = acmdln_buf;
    if (argc) *(u32*)argc = (u32)&my_argc;
    if (argv) *(u32*)argv = (u32)my_argv;
    if (env) *(u32*)env = 0;
    if (start) *(u32*)start = 0;
    (void)glob;
}
/* _acmdln is a *data* import in msvcrt: a `char *` variable, not a function.
 * The IAT slot for it must hold the address of this variable (the generator
 * does that), and the app dereferences it to get the command-line string. */
char win32_acmdln_str[] = "winmine.exe";
char *win32_data__acmdln = win32_acmdln_str;
void CDECL win32_exit(u32 code) { pe_app_exit(code); }
void CDECL win32__exit(u32 code) { pe_app_exit(code); }
void CDECL win32__cexit(void) {}
void CDECL win32__c_exit(void) {}
int CDECL win32__except_handler3(void) { return 0; }
int CDECL win32__XcptFilter(u32 code, u32 info) { (void)code; (void)info; return 0; }
static u32 rnd_state = 1;
void CDECL win32_srand(u32 seed) { rnd_state = seed ? seed : 1; }
int CDECL win32_rand(void)
{
    rnd_state = rnd_state * 1103515245u + 12345u;
    return (int)((rnd_state >> 16) & 0x7FFF);
}

/* ------------------------------------------------------------------ */
/* comctl32 / winmm                                                    */
/* ------------------------------------------------------------------ */
int WINAPI win32_InitCommonControlsEx(u32 icc) { (void)icc; return 1; }
int WINAPI win32_PlaySoundW(u32 snd, u32 hmod, u32 flags) { (void)snd; (void)hmod; (void)flags; return 1; }
