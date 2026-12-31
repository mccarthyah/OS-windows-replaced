#include "types.h"
#include "gui.h"
#include "video.h"
#include "font8x8.h"
#include "kbd.h"
#include "serial.h"
#include "thread.h"

extern int mouse_x, mouse_y, mouse_buttons;
int gui_headless = 0;   /* set by the Unicorn test harness: no real input device */
extern int mouse_delta_x, mouse_delta_y;
extern u32 get_tick_count(void);
extern void mouse_init(void);

window_t *win_start = 0;
window_t *win_active = 0;
int gui_running = 0;

/* palette */
#define C_DESKTOP      rgb(0x2B,0x5C,0x8A)
#define C_DESKTOP2     rgb(0x1E,0x3F,0x60)
#define C_WINDOW_BG    rgb(0xF0,0xF0,0xF0)
#define C_WINDOW_CLIENT rgb(0xFF,0xFF,0xFF)
#define C_BORDER       rgb(0x60,0x60,0x60)
#define C_TITLE_ACTIVE rgb(0x1A,0x5F,0xB4)
#define C_TITLE_INACT  rgb(0x80,0x90,0xA0)
#define C_CLOSE        rgb(0xC0,0x30,0x30)
#define C_BUTTON       rgb(0xE0,0xE0,0xE0)
#define C_BUTTON_HI    rgb(0xF8,0xF8,0xF8)
#define C_BUTTON_LO    rgb(0xA0,0xA0,0xA0)
#define C_TASKBAR      rgb(0x30,0x34,0x40)
#define C_TASKBAR_BTN  rgb(0x50,0x58,0x68)
#define C_SELECT       rgb(0x33,0x99,0xFF)
#define C_TEXT         rgb(0x10,0x10,0x10)

#define TITLE_H 22
#define BORDER_W 3
#define TASKBAR_H 30
#define BTN_W 16

/* ---------------- GDI drawing state ---------------- */


static gdi_state_t g_dc;

void gdi_reset_dc(void)
{
    g_dc.text_color = C_TEXT;
    g_dc.bk_color = C_WINDOW_CLIENT;
    g_dc.bk_mode = OPAQUE;
    g_dc.brush_color = C_WINDOW_BG;
    g_dc.pen_color = C_TEXT;
    g_dc.pen_width = 1;
    g_dc.pen_x = g_dc.pen_y = 0;
    g_dc.has_clip = 0;
    g_dc.org_x = g_dc.org_y = 0;
}
gdi_state_t *gdi_state(void) { return &g_dc; }

static inline void px(int x, int y, u32 c)
{
    if (g_dc.has_clip) {
        if (x < g_dc.clip_x || y < g_dc.clip_y || x >= g_dc.clip_x2 || y >= g_dc.clip_y2) return;
    }
    if (x < 0 || y < 0 || x >= (int)v_width || y >= (int)v_height) return;
    video_pixel((u32)x, (u32)y, c);
}

static void fill_rect(int x, int y, int w, int h, u32 c)
{
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) px(x+i, y+j, c);
}

static void outline_rect(int x, int y, int w, int h, u32 c)
{
    for (int i = 0; i < w; i++) { px(x+i, y, c); px(x+i, y+h-1, c); }
    for (int j = 0; j < h; j++) { px(x, y+j, c); px(x+w-1, y+j, c); }
}

static void draw_3d(int x, int y, int w, int h, u32 face, int pressed)
{
    fill_rect(x, y, w, h, face);
    u32 tl = pressed ? C_BUTTON_LO : C_BUTTON_HI;
    u32 br = pressed ? C_BUTTON_HI : C_BUTTON_LO;
    for (int i = 0; i < w; i++) { px(x+i, y, tl); px(x+i, y+h-1, br); }
    for (int j = 0; j < h; j++) { px(x, y+j, tl); px(x+w-1, y+j, br); }
}

int gdi_text_width(const char *s, int len)
{
    if (len < 0) len = (int)strlen(s);
    return len * 8;
}

void gdi_text(int x, int y, const char *s, int len, u32 fg, u32 bg, int opaque)
{
    if (len < 0) len = (int)strlen(s);
    int dx = 0;
    for (int i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\n') return;
        if (c == '\r') continue;          /* CRLF input: CR takes no cell */
        if (c < 32 || c > 126) c = '?';
        const unsigned char *g = font8x8_basic[c - 32];
        for (int row = 0; row < 8; row++)
            for (int col = 0; col < 8; col++) {
                if (g[row] & (1 << col)) px(x + dx*8 + col, y + row, fg);
                else if (opaque) px(x + dx*8 + col, y + row, bg);
            }
        dx++;
    }
}

void gdi_line(int x1, int y1, int x2, int y2, u32 color, int width)
{
    int dx = x2 - x1, dy = y2 - y1;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    int err = dx - dy;
    for (;;) {
        fill_rect(x1, y1, width, width, color);
        if (x1 == x2 && y1 == y2) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x1 += sx; }
        if (e2 < dx) { err += dx; y1 += sy; }
    }
}

/* ---------------- window helpers ---------------- */
window_t *win_from_hwnd(u32 hwnd)
{
    if (!hwnd) return 0;
    for (window_t *w = win_start; w; w = w->next)
        if (w->used && w->hwnd == hwnd) return w;
    return 0;
}

int win_client_x(window_t *w) { return w->x + BORDER_W; }
int win_client_y(window_t *w) { return w->y + TITLE_H + BORDER_W - 1; }

void win_set_title(window_t *w, const char *title)
{
    strncpy(w->title, title ? title : "", sizeof(w->title)-1);
    w->title[sizeof(w->title)-1] = 0;
}

static window_t win_pool[MAX_WINDOWS];
static int win_pool_used = 0;

window_t *win_create(const char *cls, const char *title, u32 style, int x, int y, int w, int h,
                     u32 parent_hwnd, u32 proc, int id, u32 exstyle)
{
    window_t *nw = 0;
    for (window_t *t = win_start; t; t = t->next) if (!t->used) { nw = t; break; }
    if (!nw) {
        if (win_pool_used >= MAX_WINDOWS) return 0;
        nw = &win_pool[win_pool_used++];
        if (!win_start) win_start = nw;
        else { window_t *t = win_start; while (t->next) t = t->next; t->next = nw; }
        nw->next = 0;
    }
    u32 hwnd = gui_alloc_hwnd();
    memset(nw, 0, sizeof(*nw));
    nw->used = 1;
    nw->hwnd = hwnd;
    strncpy(nw->cls, cls ? cls : "", sizeof(nw->cls)-1);
    strncpy(nw->title, title ? title : "", sizeof(nw->title)-1);
    nw->style = style;
    nw->exstyle = exstyle;
    nw->proc = proc;
    nw->parent = parent_hwnd;
    nw->id = id;
    nw->x = x; nw->y = y; nw->w = w; nw->h = h;
    nw->enabled = 1;
    nw->visible = (style & WS_VISIBLE) ? 1 : 0;
    if (parent_hwnd) nw->id = id;

    if (parent_hwnd && win_from_hwnd(parent_hwnd)) {
        window_t *p = win_from_hwnd(parent_hwnd);
        nw->cx = w; nw->cy = h;
        nw->sibling = p->child;
        p->child = nw;
    } else {
        /* top-level: w,h given are the client size; add decoration */
        nw->cx = w; nw->cy = h;
        if (style & (WS_CAPTION | WS_BORDER)) {
            nw->w = w + 2*BORDER_W;
            nw->h = h + TITLE_H + BORDER_W + ((style & WS_BORDER) ? BORDER_W : 0);
        }
        /* keep the whole decorated frame on screen */
        if (nw->w > (int)v_width) nw->w = (int)v_width;
        if (nw->h > (int)v_height - TASKBAR_H) nw->h = (int)v_height - TASKBAR_H;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x + nw->w > (int)v_width) x = (int)v_width - nw->w;
        if (y + nw->h > (int)v_height - TASKBAR_H) y = (int)v_height - TASKBAR_H - nw->h;
        nw->x = x; nw->y = y;
    }
    return nw;
}

void win_destroy(window_t *w)
{
    if (!w) return;
    /* unlink from parent's child list */
    if (w->parent) {
        window_t *p = win_from_hwnd(w->parent);
        if (p) {
            window_t **pp = &p->child;
            while (*pp) { if (*pp == w) { *pp = w->sibling; break; } pp = &(*pp)->sibling; }
        }
    }
    /* destroy children recursively */
    while (w->child) win_destroy(w->child);
    if (win_active == w) win_active = 0;
    w->used = 0;
    w->visible = 0;
}

/* ---------------- child hit box helper ---------------- */
static int child_pos(window_t *c, int *x, int *y)
{
    window_t *p = win_from_hwnd(c->parent);
    if (!p) return 0;
    *x = win_client_x(p) + c->x;
    *y = win_client_y(p) + c->y;
    return 1;
}

/* ---------------- edit control painting ---------------- */
static void paint_edit(window_t *w)
{
    int cx, cy;
    if (!child_pos(w, &cx, &cy)) return;
    fill_rect(cx, cy, w->cx, w->cy, rgb(0xFF,0xFF,0xFF));
    outline_rect(cx, cy, w->cx, w->cy, rgb(0x7A,0x7A,0x7A));
    if (!w->text) return;
    int pad = 4;
    int line_w = w->cx - 2*pad;
    int chars_per_line = line_w / 8;
    if (chars_per_line < 1) chars_per_line = 1;
    int line_h = 14;
    int y = cy + pad - w->vscroll;
    int col = 0, line_start = 0;
    int caret_drawn = 0;
    int caret_y = cy + pad - w->vscroll, caret_x = cx + pad - w->hscroll;
    int multiline = (w->style & ES_MULTILINE) ? 1 : 0;

    g_dc.has_clip = 1;
    g_dc.clip_x = cx + 1; g_dc.clip_y = cy + 1; g_dc.clip_x2 = cx + w->cx - 1; g_dc.clip_y2 = cy + w->cy - 1;

    for (int i = 0; i <= w->text_len; i++) {
        int force_break = 0;
        if (i == w->text_len) force_break = 1;
        else if (w->text[i] == '\n') force_break = 1;
        else if (col >= chars_per_line) force_break = 1;

        if (force_break) {
            int draw_len = i - line_start;
            if (y + line_h > cy && y < cy + w->cy)
                gdi_text(cx + pad - w->hscroll, y, w->text + line_start, draw_len, C_TEXT, 0xFFFFFF, 1);
            if (w->caret >= line_start && w->caret <= i && !caret_drawn) {
                caret_y = y; caret_x = cx + pad + (w->caret - line_start)*8 - w->hscroll;
                caret_drawn = 1;
            }
            y += line_h;
            if (i == w->text_len) break;
            if (w->text[i] == '\n') { line_start = i + 1; col = 0; }
            else { line_start = i; col = 0; i--; }   /* word-wrap: re-handle this char on new line */
        } else {
            col++;
        }
    }
    if (!caret_drawn) { caret_y = y; caret_x = cx + pad - w->hscroll; }
    if (w->focused && ((get_tick_count() / 50) & 1) == 0) {
        if (caret_x >= cx + 1 && caret_x < cx + w->cx - 1)
            fill_rect(caret_x, caret_y, 1, line_h - 2, rgb(0,0,0));
    }
    g_dc.has_clip = 0;
}

static void paint_button(window_t *w)
{
    int cx, cy;
    if (!child_pos(w, &cx, &cy)) return;
    draw_3d(cx, cy, w->cx, w->cy, w->enabled ? C_BUTTON : rgb(0xC8,0xC8,0xC8), w->button_down);
    int tw = gdi_text_width(w->title, -1);
    int tx = cx + (w->cx - tw)/2 + (w->button_down ? 1 : 0);
    int ty = cy + (w->cy - 8)/2 + (w->button_down ? 1 : 0);
    fill_rect(tx, ty, tw, 8, w->enabled ? C_BUTTON : rgb(0xC8,0xC8,0xC8));
    gdi_text(tx, ty, w->title, -1, w->enabled ? C_TEXT : rgb(0x80,0x80,0x80), C_BUTTON, 0);
}

static void paint_static(window_t *w)
{
    int cx, cy;
    if (!child_pos(w, &cx, &cy)) return;
    fill_rect(cx, cy, w->cx, w->cy, C_WINDOW_BG);
    gdi_text(cx + 2, cy + (w->cy >= 16 ? (w->cy-8)/2 : 0), w->title, -1, C_TEXT, C_WINDOW_BG, 0);
}

int is_cls(window_t *w, const char *cls)
{
    for (int i = 0; i < 8; i++) {
        char a = w->cls[i], b = cls[i];
        if (a >= 'a' && a <= 'z') a -= 32;
        if (b >= 'a' && b <= 'z') b -= 32;
        if (a != b) return 0;
        if (!a) return 1;
    }
    return 1;
}

static void paint_child(window_t *w)
{
    if (is_cls(w, "EDIT")) paint_edit(w);
    else if (is_cls(w, "BUTTON")) paint_button(w);
    else if (is_cls(w, "STATIC")) paint_static(w);
    else {
        int cx, cy;
        if (child_pos(w, &cx, &cy)) fill_rect(cx, cy, w->cx, w->cy, C_SELECT);
    }
}

static void draw_window_frame(window_t *w)
{
    int active = (w == win_active);
    u32 title_color = active ? C_TITLE_ACTIVE : C_TITLE_INACT;
    fill_rect(w->x, w->y, w->w, w->h, C_WINDOW_BG);
    outline_rect(w->x, w->y, w->w, w->h, rgb(0x20,0x20,0x20));
    if (w->style & (WS_CAPTION | WS_BORDER)) {
        fill_rect(w->x+1, w->y+1, w->w-2, TITLE_H, title_color);
        gdi_text(w->x + 6, w->y + 7, w->title, -1, rgb(0xFF,0xFF,0xFF), title_color, 0);
        int bx = w->x + w->w - BTN_W - 5, by = w->y + 4;
        fill_rect(bx, by, BTN_W, 15, active ? C_CLOSE : rgb(0x90,0x90,0x90));
        outline_rect(bx, by, BTN_W, 15, rgb(0x50,0x20,0x20));
        gdi_text(bx + 4, by + 4, "x", 1, rgb(0xFF,0xFF,0xFF), active ? C_CLOSE : rgb(0x90,0x90,0x90), 1);
        fill_rect(win_client_x(w)-1, win_client_y(w)-1, w->cx+2, w->cy+2, rgb(0x80,0x80,0x80));
    }
    fill_rect(win_client_x(w), win_client_y(w), w->cx, w->cy, C_WINDOW_CLIENT);
}

void win_draw_window(window_t *w)
{
    if (!w || !w->used || !w->visible) return;
    if (w->parent) { paint_child(w); return; }
    if (w->is_desktop) { gui_show_desktop(); return; }

    gdi_state_t saved = g_dc;
    gdi_reset_dc();
    draw_window_frame(w);
    g_dc.has_clip = 1;
    g_dc.clip_x = win_client_x(w); g_dc.clip_y = win_client_y(w);
    g_dc.clip_x2 = g_dc.clip_x + w->cx; g_dc.clip_y2 = g_dc.clip_y + w->cy;
    /* App drawing code (FillRect/TextOutA/...) works in client coordinates. */
    g_dc.org_x = win_client_x(w); g_dc.org_y = win_client_y(w);
    gui_dispatch_paint(w);
    g_dc.org_x = g_dc.org_y = 0;
    g_dc.has_clip = 0;
    for (window_t *c = w->child; c; c = c->sibling)
        if (c->used && c->visible) paint_child(c);
    g_dc = saved;
}

/* ---------------- desktop + taskbar ---------------- */
typedef struct desktop_icon { int x, y, w, h; const char *label; const char *exe; } desktop_icon_t;
static desktop_icon_t desk_icons[] = {
    { 16, 16, 56, 64, "Notepad", "notepad.exe" },
    { 16, 96, 56, 64, "Minesweeper", "mines.exe" },
    { 16, 176, 56, 64, "WinMine", "winmine.exe" },
};
#define NDESK_ICONS ((int)(sizeof(desk_icons)/sizeof(desk_icons[0])))

static void draw_desktop_icon(desktop_icon_t *di)
{
    int x = di->x, y = di->y;
    fill_rect(x + 8, y, 32, 36, rgb(0xF8,0xF8,0xF8));
    outline_rect(x + 8, y, 32, 36, rgb(0x30,0x30,0x30));
    fill_rect(x + 12, y + 6, 24, 3, rgb(0x1A,0x5F,0xB4));
    fill_rect(x + 12, y + 13, 20, 2, rgb(0x70,0x70,0x70));
    fill_rect(x + 12, y + 18, 22, 2, rgb(0x70,0x70,0x70));
    fill_rect(x + 12, y + 23, 16, 2, rgb(0x70,0x70,0x70));
    int tw = gdi_text_width(di->label, -1);
    fill_rect(x + (56 - tw)/2 - 2, y + 40, tw + 4, 12, rgb(0x10,0x20,0x40));
    gdi_text(x + (56 - tw)/2, y + 42, di->label, -1, rgb(0xFF,0xFF,0xFF), 0, 0);
}

void gui_show_desktop(void)
{
    int desk_h = (int)v_height - TASKBAR_H;
    if (desk_h < 0) desk_h = 0;
    for (int y = 0; y < desk_h; y++) {
        u32 c = ((y / 96) & 1) ? C_DESKTOP : C_DESKTOP2;
        for (u32 x = 0; x < v_width; x++) video_pixel(x, (u32)y, c);
    }
    for (int i = 0; i < NDESK_ICONS; i++) draw_desktop_icon(&desk_icons[i]);
    /* taskbar */
    fill_rect(0, v_height - TASKBAR_H, v_width, TASKBAR_H, C_TASKBAR);
    fill_rect(0, v_height - TASKBAR_H, v_width, 1, rgb(0x60,0x70,0x90));
    draw_3d(4, v_height - TASKBAR_H + 4, 70, TASKBAR_H - 8, rgb(0x3A,0x7A,0xC0), 0);
    gdi_text(22, v_height - TASKBAR_H + 11, "Start", -1, 0xFFFFFF, rgb(0x3A,0x7A,0xC0), 0);
    int bx = 84;
    for (window_t *w = win_start; w; w = w->next) {
        if (!w->used || w->parent || w->is_desktop || !w->visible) continue;
        int bw = 140;
        if (bx + bw > (int)v_width - 60) break;
        draw_3d(bx, v_height - TASKBAR_H + 4, bw, TASKBAR_H - 8, (w == win_active) ? C_TASKBAR_BTN : rgb(0x3A,0x40,0x50), w == win_active);
        char tl[16]; int i = 0;
        while (i < 14 && w->title[i]) { tl[i] = w->title[i]; i++; }
        tl[i] = 0;
        gdi_text(bx + 8, v_height - TASKBAR_H + 11, tl, -1, 0xFFFFFF, 0, 0);
        bx += bw + 4;
    }
    /* clock (mm:ss since boot) */
    u32 ticks = get_tick_count();
    int secs = (int)(ticks / 100);
    int mm = (secs / 60) % 60, ss = secs % 60;
    char clock[8];
    clock[0] = '0' + (mm / 10) % 10; clock[1] = '0' + mm % 10; clock[2] = ':';
    clock[3] = '0' + (ss / 10) % 10; clock[4] = '0' + ss % 10; clock[5] = 0;
    gdi_text(v_width - 56, v_height - TASKBAR_H + 11, clock, -1, 0xD0D0D0, C_TASKBAR, 1);
}

/* ---------------- hit testing ---------------- */
static window_t *child_at(window_t *parent, int mx, int my)
{
    for (window_t *c = parent->child; c; c = c->sibling) {
        if (!c->used || !c->visible) continue;
        int cx, cy;
        if (!child_pos(c, &cx, &cy)) continue;
        if (mx >= cx && mx < cx + c->cx && my >= cy && my < cy + c->cy) return c;
    }
    return 0;
}

static window_t *window_at(int mx, int my)
{
    /* iterate list; windows later in the list are above earlier ones */
    window_t *found = 0;
    for (window_t *w = win_start; w; w = w->next)
        if (w->used && w->visible && !w->parent && !w->is_desktop &&
            mx >= w->x && mx < w->x + w->w && my >= w->y && my < w->y + w->h)
            found = w;
    return found;
}

static void raise_window(window_t *w)
{
    if (!w || w == win_start) return;
    window_t *prev = 0, *cur = win_start;
    while (cur && cur != w) { prev = cur; cur = cur->next; }
    if (!cur) return;
    if (prev) prev->next = w->next;
    w->next = 0;
    window_t *t = win_start;
    while (t->next) t = t->next;
    t->next = w;
}

/* ---------------- focus ---------------- */
window_t *gui_focused_child(void)
{
    for (window_t *w = win_start; w; w = w->next)
        if (w->used && w->focused && w->parent) return w;
    return 0;
}

void gui_set_focus(window_t *w)
{
    if (win_active == w) { if (w) w->focused = 1; }
    if (win_active && win_active != w) win_active->focused = 0;
    win_active = w;
    if (w) w->focused = 1;
}

void gui_set_focus_child(window_t *c)
{
    window_t *old = gui_focused_child();
    if (old == c) return;
    if (old) old->focused = 0;
    if (c) { c->focused = 1; gui_set_focus(win_from_hwnd(c->parent) ? win_from_hwnd(c->parent) : c); }
}

static window_t *first_focusable_child(window_t *w)
{
    for (window_t *c = w->child; c; c = c->sibling)
        if (c->used && c->visible && c->enabled && is_cls(c, "EDIT")) return c;
    for (window_t *c = w->child; c; c = c->sibling)
        if (c->used && c->visible && c->enabled) return c;
    return 0;
}

/* ---------------- edit control editing ---------------- */
void win_edit_insert(window_t *w, char c)
{
    if (!w->text) return;
    if (w->text_len + 1 >= w->text_cap) return;
    memmove(w->text + w->caret + 1, w->text + w->caret, w->text_len - w->caret);
    w->text[w->caret++] = c;
    w->text_len++;
    w->text[w->text_len] = 0;
    if (w->parent) gui_post_message(w->parent, WM_COMMAND, 0x0300 | (w->id & 0xFFFF), 0);
}

void win_edit_backspace(window_t *w)
{
    if (!w->text || w->caret <= 0) return;
    memmove(w->text + w->caret - 1, w->text + w->caret, w->text_len - w->caret + 1);
    w->caret--; w->text_len--;
    if (w->parent) gui_post_message(w->parent, WM_COMMAND, 0x0300 | (w->id & 0xFFFF), 0);
}

void win_edit_delete(window_t *w)
{
    if (!w->text || w->caret >= w->text_len) return;
    memmove(w->text + w->caret, w->text + w->caret + 1, w->text_len - w->caret);
    w->text_len--;
    if (w->parent) gui_post_message(w->parent, WM_COMMAND, 0x0300 | (w->id & 0xFFFF), 0);
}

/* handle a navigation/control key in an edit control. returns 1 if handled */
int win_edit_key(window_t *w, int k)
{
    int line_w = w->cx - 8;
    int cpl = line_w / 8;
    if (cpl < 1) cpl = 1;
    switch (k) {
    case K_LEFT: if (w->caret > 0) w->caret--; return 1;
    case K_RIGHT: if (w->caret < w->text_len) w->caret++; return 1;
    case K_HOME: {
        int i = w->caret;
        while (i > 0 && w->text[i-1] != '\n') i--;
        w->caret = i;
        return 1;
    }
    case K_END: {
        int i = w->caret;
        while (i < w->text_len && w->text[i] != '\n') i++;
        w->caret = i;
        return 1;
    }
    case K_UP: {
        /* move up one line: find start of current line, then previous line start */
        int ls = w->caret;
        while (ls > 0 && w->text[ls-1] != '\n') ls--;
        int col = w->caret - ls;
        int pls = ls;
        if (pls > 0) pls--;   /* skip newline */
        int pls2 = pls;
        while (pls2 > 0 && w->text[pls2-1] != '\n') pls2--;
        int plen = pls - pls2;
        w->caret = pls2 + (col < plen ? col : plen);
        return 1;
    }
    case K_DOWN: {
        int le = w->caret;
        while (le < w->text_len && w->text[le] != '\n') le++;
        int ls = w->caret;
        while (ls > 0 && w->text[ls-1] != '\n') ls--;
        int col = w->caret - ls;
        if (le >= w->text_len) return 1;
        int nls = le + 1;
        int nle = nls;
        while (nle < w->text_len && w->text[nle] != '\n') nle++;
        int nlen = nle - nls;
        w->caret = nls + (col < nlen ? col : nlen);
        return 1;
    }
    case K_DEL: win_edit_delete(w); return 1;
    case K_PGUP: w->vscroll -= w->cy - 28; if (w->vscroll < 0) w->vscroll = 0; return 1;
    case K_PGDN: w->vscroll += w->cy - 28; return 1;
    case '\b': win_edit_backspace(w); return 1;
    }
    (void)cpl;
    return 0;
}

/* ---------------- z-order of top-level windows: draw in order ---------------- */
static int is_top_window(window_t *w)
{
    return w->used && w->visible && !w->parent && !w->is_desktop;
}

void gui_repaint_all(void)
{
    gui_show_desktop();
    for (window_t *w = win_start; w; w = w->next)
        if (is_top_window(w)) win_draw_window(w);
}

/* ---------------- cursor ---------------- */
static const char *cursor_rows[16] = {
    "X           ",
    "XX          ",
    "X.X         ",
    "X..X        ",
    "X...X       ",
    "X....X      ",
    "X.....X     ",
    "X......X    ",
    "X.......X   ",
    "X........X  ",
    "X.....XXXXX ",
    "X..X..X     ",
    "XX..X..X    ",
    "X....X..X   ",
    "     X..X   ",
    "      XX    ",
};

static int cur_last_x = -1, cur_last_y = -1;

static void draw_cursor_at(int x, int y)
{
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 12; i++) {
            char c = cursor_rows[j][i];
            if (c == 'X') video_pixel(x+i, y+j, 0x000000);
            else if (c == '.') video_pixel(x+i, y+j, 0xFFFFFF);
        }
}

static void restore_cursor_area(int x, int y)
{
    if (x < 0 || y < 0) return;
    window_t *w = window_at(x, y);
    if (w) win_draw_window(w);
    else {
        /* desktop or taskbar: redraw cheap regions */
        if ((int)v_height - TASKBAR_H <= y) gui_show_desktop();
        else {
            for (int j = 0; j < 16; j++)
                for (int i = 0; i < 12; i++) {
                    int px_ = x + i, py_ = y + j;
                    if (px_ < 0 || py_ < 0 || px_ >= (int)v_width || py_ >= (int)v_height) continue;
                    u32 c = ((py_ / 96) & 1) ? C_DESKTOP : C_DESKTOP2;
                    video_pixel(px_, py_, c);
                }
            for (int i = 0; i < NDESK_ICONS; i++) {
                desktop_icon_t *di = &desk_icons[i];
                if (x + 16 >= di->x && x <= di->x + di->w && y + 16 >= di->y && y <= di->y + di->h + 16)
                    draw_desktop_icon(di);
            }
        }
    }
}

void gui_cursor_tick(void)
{
    if (mouse_x == cur_last_x && mouse_y == cur_last_y) {
        /* still redraw caret blink */
        window_t *fc = gui_focused_child();
        if (fc && fc->parent) {
            window_t *p = win_from_hwnd(fc->parent);
            if (p) win_draw_window(p);
        }
        return;
    }
    if (cur_last_x >= 0) restore_cursor_area(cur_last_x, cur_last_y);
    draw_cursor_at(mouse_x, mouse_y);
    cur_last_x = mouse_x; cur_last_y = mouse_y;
}

/* ---------------- drag state ---------------- */
static int dragging = 0;
static int drag_ox = 0, drag_oy = 0;
static window_t *drag_w = 0;
static int last_mb = 0;
static int mb_mode = 0;
static window_t *mb_win = 0;
static char mb_result = 0;

/* insert char into the focused edit of w (if any) */
static window_t *find_focused_edit(window_t *w)
{
    window_t *fc = gui_focused_child();
    if (fc && win_from_hwnd(fc->parent) == w && is_cls(fc, "EDIT")) return fc;
    return 0;
}

/* ---------------- main input pump (called every timer tick) ---------------- */
void gui_start_menu(void);
void gui_input_pump(void)
{
    int mb = mouse_buttons;
    int pressed = (mb & 1) && !(last_mb & 1);
    int released = !(mb & 1) && (last_mb & 1);
    int rpressed = (mb & 2) && !(last_mb & 2);
    int rreleased = !(mb & 2) && (last_mb & 2);
    int mx = mouse_x, my = mouse_y;

    /* -------- keyboard -------- */
    while (kbd_available()) {
        int k = kbd_getchar();
        if (k < 0) break;
        window_t *active = win_active;
        window_t *edit = active ? find_focused_edit(active) : 0;
        if (!edit && active) {
            /* focus defaults to the first EDIT child */
            window_t *c = first_focusable_child(active);
            if (c) gui_set_focus_child(c);
            edit = active ? find_focused_edit(active) : 0;
        }
        if (k >= 0x80) {
            int vk = 0;
            switch (k) {
            case K_UP: vk = VK_UP; break; case K_DOWN: vk = VK_DOWN; break;
            case K_LEFT: vk = VK_LEFT; break; case K_RIGHT: vk = VK_RIGHT; break;
            case K_HOME: vk = 0x24; break; case K_END: vk = 0x23; break;
            case K_PGUP: vk = 0x21; break; case K_PGDN: vk = 0x22; break;
            case K_DEL: vk = VK_DELETE; break;
            }
            if (edit) {
                win_edit_key(edit, k);
                if (active) { win_draw_window(active); }
                if (vk) gui_send_message(edit->hwnd, WM_KEYDOWN, (u32)vk, 1);
            } else if (active) {
                gui_send_message(active->hwnd, WM_KEYDOWN, (u32)vk, 1);
            }
            continue;
        }
        if (k == '\b') {
            if (edit) { win_edit_backspace(edit); win_draw_window(active); gui_send_message(edit->hwnd, WM_KEYDOWN, VK_BACK, 1); }
            else if (active) gui_send_message(active->hwnd, WM_KEYDOWN, VK_BACK, 1);
            continue;
        }
        if (k == '\n') {
            if (edit && (edit->style & ES_MULTILINE)) {
                win_edit_insert(edit, '\n');
                win_draw_window(active);
                gui_send_message(edit->hwnd, WM_CHAR, '\r', 1);
            } else if (edit || active) {
                /* default button gets WM_COMMAND IDOK */
                window_t *tgt = active;
                if (tgt) {
                    int handled = 0;
                    for (window_t *c = tgt->child; c; c = c->sibling)
                        if (c->used && (is_cls(c, "BUTTON"))) {
                            gui_send_message(tgt->hwnd, WM_COMMAND, (u32)c->id, c->hwnd);
                            handled = 1;
                        }
                    if (!handled) gui_send_message(tgt->hwnd, WM_KEYDOWN, VK_RETURN, 1);
                }
            }
            continue;
        }
        if (k == '\t') {
            if (active) {
                /* focus next control */
                window_t *c = first_focusable_child(active);
                window_t *next = 0;
                if (c) {
                    next = c->sibling;
                    if (!next) next = c;
                    gui_set_focus_child(next);
                    win_draw_window(active);
                }
            }
            continue;
        }
        if (k == 27) {
            if (active) gui_send_message(active->hwnd, WM_KEYDOWN, VK_ESCAPE, 1);
            continue;
        }
        /* printable */
        if (edit) {
            win_edit_insert(edit, (char)k);
            win_draw_window(active);
            gui_send_message(edit->hwnd, WM_CHAR, (u32)k, 1);
        } else if (active) {
            gui_send_message(active->hwnd, WM_KEYDOWN, (u32)k, 1);
            gui_send_message(active->hwnd, WM_CHAR, (u32)k, 1);
        }
    }

    /* -------- modal message box -------- */
    if (mb_win) {
        /* drawn in gui_message_box; handled there */
    }

    /* -------- mouse press -------- */
    if (pressed) {
        /* taskbar first */
        if (my >= (int)v_height - TASKBAR_H) {
            if (mx < 80) {
                /* start menu */
                gui_start_menu();
            } else {
                int bx = 84;
                for (window_t *w = win_start; w; w = w->next) {
                    if (!is_top_window(w)) continue;
                    int bw = 140;
                    if (mx >= bx && mx < bx + bw) {
                        gui_set_focus(w); raise_window(w); gui_repaint_all();
                        break;
                    }
                    bx += bw + 4;
                }
            }
            last_mb = mb;
            return;
        }
        window_t *w = window_at(mx, my);
        if (w) {
            /* close button? */
            int cbx = w->x + w->w - BTN_W - 5, cby = w->y + 4;
            if ((w->style & (WS_CAPTION|WS_BORDER)) && mx >= cbx && mx < cbx + BTN_W && my >= cby && my < cby + 15) {
                raise_window(w);
                gui_set_focus(w);
                gui_send_message(w->hwnd, WM_CLOSE, 0, 0);
                gui_repaint_all();
                last_mb = mb;
                return;
            }
            window_t *c = child_at(w, mx, my);
            if (c) {
                gui_set_focus_child(c);
                int cx = mx - win_client_x(w), cy = my - win_client_y(w);
                s32 lp = ((cy & 0xFFFF) << 16) | (cx & 0xFFFF);
                gui_send_message(c->hwnd, WM_LBUTTONDOWN, 1, lp);
                if (c->button_down) { mb_win = c; }
                win_draw_window(w);
                last_mb = mb;
                return;
            }
            gui_set_focus(w);
            raise_window(w);
            if ((w->style & (WS_CAPTION|WS_BORDER)) && my < w->y + TITLE_H) {
                dragging = 1; drag_w = w; drag_ox = mx - w->x; drag_oy = my - w->y;
            } else {
                int cx = mx - win_client_x(w), cy = my - win_client_y(w);
                gui_send_message(w->hwnd, WM_LBUTTONDOWN, 1, ((cy & 0xFFFF) << 16) | (cx & 0xFFFF));
            }
            gui_repaint_all();
        } else {
            /* desktop icons */
            for (int i = 0; i < NDESK_ICONS; i++) {
                desktop_icon_t *di = &desk_icons[i];
                if (mx >= di->x && mx < di->x + di->w && my >= di->y && my < di->y + di->h + 16) {
                    extern int win32_run_exe(const char *name);
                    win32_run_exe(di->exe);
                    break;
                }
            }
        }
    }

    if (dragging && drag_w && (mb & 1)) {
        int nx = mx - drag_ox, ny = my - drag_oy;
        if (ny < 0) ny = 0;
        if (nx + 40 > (int)v_width) nx = (int)v_width - 40;
        if (ny + TITLE_H > (int)v_height - TASKBAR_H) ny = (int)v_height - TASKBAR_H - TITLE_H;
        if (nx != drag_w->x || ny != drag_w->y) {
            drag_w->x = nx; drag_w->y = ny;
            gui_repaint_all();
            gui_send_message(drag_w->hwnd, WM_MOVE, 0, ((ny & 0xFFFF) << 16) | (nx & 0xFFFF));
        }
    }
    if (dragging && !(mb & 1)) dragging = 0;

    /* right button: WM_RBUTTONDOWN / WM_RBUTTONUP (used by Minesweeper marking) */
    if (rpressed && !mb_win) {
        window_t *w = window_at(mx, my);
        if (w) {
            window_t *c = child_at(w, mx, my);
            if (!c) {
                int cx = mx - win_client_x(w), cy = my - win_client_y(w);
                gui_set_focus(w);
                raise_window(w);
                gui_send_message(w->hwnd, WM_RBUTTONDOWN, 2, ((cy & 0xFFFF) << 16) | (cx & 0xFFFF));
                gui_repaint_all();
            }
        }
    }
    if (rreleased) {
        window_t *w = window_at(mx, my);
        if (w) {
            window_t *c = child_at(w, mx, my);
            if (!c) {
                int cx = mx - win_client_x(w), cy = my - win_client_y(w);
                gui_send_message(w->hwnd, WM_RBUTTONUP, 0, ((cy & 0xFFFF) << 16) | (cx & 0xFFFF));
                if (w->proc) gui_repaint_all();
            }
        }
    }

    /* mouse-up on a top-level window client (app windows track press/release) */
    if (released && !mb_win) {
        window_t *w = window_at(mx, my);
        if (w) {
            window_t *c = child_at(w, mx, my);
            if (!c) {
                int cx = mx - win_client_x(w), cy = my - win_client_y(w);
                gui_send_message(w->hwnd, WM_LBUTTONUP, 0, ((cy & 0xFFFF) << 16) | (cx & 0xFFFF));
                if (w->proc) gui_repaint_all();
            }
        }
    }

    /* mouse-up on a pressed control */
    if (released && mb_win) {
        window_t *c = mb_win;
        mb_win = 0;
        if (c->button_down) {
            c->button_down = 0;
            window_t *p = win_from_hwnd(c->parent);
            int inside = 0;
            if (p) {
                int cx = mx - win_client_x(p) - c->x, cy = my - win_client_y(p) - c->y;
                inside = (cx >= 0 && cx < c->cx && cy >= 0 && cy < c->cy);
                win_draw_window(p);
            }
            gui_send_message(c->hwnd, WM_LBUTTONUP, 0, 0);
            if (inside && p) {
                gui_send_message(p->hwnd, WM_COMMAND, (u32)(c->id & 0xFFFF), c->hwnd);
            }
        }
    }

    /* mouse moved with button down on a window client: forward WM_MOUSEMOVE */
    if ((mb & 1) && !dragging) {
        window_t *w = window_at(mx, my);
        if (w) {
            int cx = mx - win_client_x(w), cy = my - win_client_y(w);
            gui_send_message(w->hwnd, WM_MOUSEMOVE, 1, ((cy & 0xFFFF) << 16) | (cx & 0xFFFF));
        }
    }
    last_mb = mb;
}

/* ---------------- start menu ---------------- */
void gui_start_menu(void)
{
    int smw = 180, smh = 116;
    int smx = 4, smy = (int)v_height - TASKBAR_H - smh;
    fill_rect(smx, smy, smw, smh, rgb(0xE8,0xE8,0xE8));
    outline_rect(smx, smy, smw, smh, rgb(0x60,0x60,0x60));
    fill_rect(smx, smy, smw, 18, rgb(0x1A,0x5F,0xB4));
    gdi_text(smx + 8, smy + 5, "OS-windows-replaced", -1, 0xFFFFFF, rgb(0x1A,0x5F,0xB4), 0);
    gdi_text(smx + 10, smy + 26, "Notepad", -1, 0x000000, rgb(0xE8,0xE8,0xE8), 1);
    gdi_text(smx + 10, smy + 44, "Minesweeper", -1, 0x000000, rgb(0xE8,0xE8,0xE8), 1);
    gdi_text(smx + 10, smy + 62, "WinMine (real XP binary)", -1, 0x000000, rgb(0xE8,0xE8,0xE8), 1);
    gdi_text(smx + 10, smy + 88, "(click to launch)", -1, 0x606060, rgb(0xE8,0xE8,0xE8), 1);

    /* wait for a click on a menu item */
    int prev = mouse_buttons & 1;
    for (;;) {
        gui_cursor_tick();
        int now = mouse_buttons & 1;
        if (now && !prev) {
            if (mouse_x >= smx && mouse_x < smx + smw && mouse_y >= smy + 22 && mouse_y < smy + 40) {
                extern int win32_run_exe(const char *name);
                gui_repaint_all();
                win32_run_exe("notepad.exe");
                return;
            }
            if (mouse_x >= smx && mouse_x < smx + smw && mouse_y >= smy + 40 && mouse_y < smy + 58) {
                extern int win32_run_exe(const char *name);
                gui_repaint_all();
                win32_run_exe("mines.exe");
                return;
            }
            if (mouse_x >= smx && mouse_x < smx + smw && mouse_y >= smy + 58 && mouse_y < smy + 78) {
                extern int win32_run_exe(const char *name);
                gui_repaint_all();
                win32_run_exe("winmine.exe");
                return;
            }
            if (mouse_y < smy || mouse_y >= smy + smh || mouse_x >= smx + smw) break;
        }
        if (kbd_available()) { kbd_getchar(); break; }
        thread_sleep(20);
    }
    gui_repaint_all();
}

/* ---------------- message box (modal) ---------------- */
int gui_message_box(const char *text, const char *caption, u32 type)
{
    int two = 0;
    if ((type & 0xF) == MB_OKCANCEL || (type & 0xF) == MB_YESNO) two = 1;
    int yesno = ((type & 0xF) == MB_YESNO);
    int nlines = 1, maxw = 0, cur = 0;
    for (const char *p = text; *p; p++) {
        if (*p == '\n') { nlines++; if (cur > maxw) maxw = cur; cur = 0; }
        else cur++;
    }
    if (cur > maxw) maxw = cur;
    int dlgw = maxw * 8 + 70;
    if (dlgw < 280) dlgw = 280;
    if (dlgw > (int)v_width - 40) dlgw = (int)v_width - 40;
    int text_h = nlines * 14;
    int dlgh = 24 + text_h + 16 + 34;
    int x = ((int)v_width - dlgw) / 2, y = ((int)v_height - dlgh) / 2;
    int okx = two ? x + dlgw/2 - 90 : x + (dlgw - 80)/2;
    int cx2 = x + dlgw/2 + 10;
    int by = y + dlgh - 34;
    const char *labels[2] = { "OK", yesno ? "Yes" : "Cancel" };
    if (two && !yesno) labels[0] = "OK";

    int prev = 0;
    int spins = 0;
    for (;;) {
        /* In a headless run (no mouse/keyboard events will ever arrive) a
         * modal dialog must not spin forever: draw it once and return the
         * default button so the app keeps running. */
        if (gui_headless && ++spins > 1) return yesno ? IDYES : IDOK;
        fill_rect(x, y, dlgw, dlgh, rgb(0xF0,0xF0,0xF0));
        fill_rect(x, y, dlgw, 22, rgb(0x1A,0x5F,0xB4));
        outline_rect(x, y, dlgw, dlgh, rgb(0x30,0x30,0x30));
        gdi_text(x + 8, y + 7, caption ? caption : "Message", -1, 0xFFFFFF, rgb(0x1A,0x5F,0xB4), 0);
        int ty = y + 32;
        for (const char *p = text; *p; ) {
            const char *e = p;
            while (*e && *e != '\n') e++;
            gdi_text(x + 20, ty, p, (int)(e - p), rgb(0x10,0x10,0x10), rgb(0xF0,0xF0,0xF0), 1);
            ty += 14;
            p = e;
            if (*p == '\n') p++;
        }
        for (int b = 0; b < (two ? 2 : 1); b++) {
            int bx = b == 0 ? okx : cx2;
            draw_3d(bx, by, 80, 24, C_BUTTON, 0);
            int tw = gdi_text_width(labels[b], -1);
            gdi_text(bx + (80 - tw)/2, by + 8, labels[b], -1, rgb(0x10,0x10,0x10), C_BUTTON, 1);
        }
        draw_cursor_at(mouse_x, mouse_y);

        int mb = mouse_buttons & 1;
        if (mb && !prev) {
            if (mouse_y >= by && mouse_y < by + 24) {
                if (mouse_x >= okx && mouse_x < okx + 80) { gui_repaint_all(); return yesno ? IDYES : IDOK; }
                if (two && mouse_x >= cx2 && mouse_x < cx2 + 80) { gui_repaint_all(); return yesno ? IDNO : IDCANCEL; }
            }
        }
        prev = mb;
        if (kbd_available()) {
            int k = kbd_getchar();
            if (k == '\n' || k == ' ' || k == 27) { gui_repaint_all(); return k == 27 && two ? (yesno?IDNO:IDCANCEL) : IDOK; }
        }
        thread_sleep(20);
    }
    (void)mb_result;
}

/* ---------------- initialization ---------------- */
void gui_init(void)
{
    gdi_reset_dc();
    /* create a desktop pseudo-window so the list is never empty */
    window_t *d = win_create("DESKTOP", "Desktop", WS_POPUP, 0, 0, (int)v_width, (int)v_height - TASKBAR_H, 0, 0, 0, 0);
    if (d) { d->is_desktop = 1; d->visible = 1; }
}

void gui_close_all_app_windows(void)
{
    window_t *w = win_start;
    while (w) {
        window_t *next = w->next;
        if (w->used && !w->parent && !w->is_desktop) win_destroy(w);
        w = next;
    }
    win_active = 0;
    gui_repaint_all();
}
