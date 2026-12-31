#ifndef GUI_H
#define GUI_H
#include "types.h"

/* ---------------- shared Win32-ish constants ---------------- */
#define WM_NULL          0x0000
#define WM_CREATE        0x0001
#define WM_DESTROY       0x0002
#define WM_MOVE          0x0003
#define WM_SIZE          0x0005
#define WM_ACTIVATE      0x0006
#define WM_PAINT         0x000F
#define WM_CLOSE         0x0010
#define WM_QUIT          0x0012
#define WM_SHOWWINDOW    0x0018
#define WM_SETFOCUS      0x0007
#define WM_KILLFOCUS     0x0008
#define WM_ERASEBKGND    0x0014
#define WM_KEYDOWN       0x0100
#define WM_KEYUP         0x0101
#define WM_CHAR          0x0102
#define WM_COMMAND       0x0111
#define WM_TIMER         0x0113
#define WM_MOUSEMOVE     0x0200
#define WM_LBUTTONDOWN   0x0201
#define WM_LBUTTONUP     0x0202
#define WM_LBUTTONDBLCLK 0x0203
#define WM_RBUTTONDOWN   0x0204
#define WM_RBUTTONUP     0x0205
#define WM_MOUSEWHEEL    0x020A

#define WS_OVERLAPPED      0x00000000
#define WS_CAPTION         0x00C00000
#define WS_BORDER          0x00800000
#define WS_VISIBLE         0x10000000
#define WS_CHILD           0x40000000
#define WS_POPUP           0x80000000
#define WS_CLIPCHILDREN    0x02000000
#define WS_VSCROLL         0x00200000
#define WS_HSCROLL         0x00100000
#define CW_USEDEFAULT      0x80000000
#define SW_HIDE            0
#define SW_SHOWNORMAL      1
#define SW_SHOW            5
#define SW_SHOWMINIMIZED   2
#define SW_SHOWMAXIMIZED   3

#define BS_PUSHBUTTON      0x00000000
#define BS_DEFPUSHBUTTON   0x00000001
#define BS_CHECKBOX        0x00000002
#define ES_LEFT            0x0000
#define ES_CENTER          0x0001
#define ES_RIGHT           0x0002
#define ES_MULTILINE       0x0004
#define ES_AUTOVSCROLL     0x0040
#define ES_AUTOHSCROLL     0x0080
#define ES_PASSWORD        0x0020
#define ES_READONLY        0x0800
#define SS_LEFT            0x00000000
#define LBS_NOTIFY         0x0001
#define MB_OK              0x0
#define MB_OKCANCEL        0x1
#define MB_YESNO           0x4
#define MB_ICONERROR       0x10
#define MB_ICONQUESTION    0x20
#define MB_ICONWARNING     0x30
#define MB_ICONINFORMATION 0x40
#define IDOK               1
#define IDCANCEL           2
#define IDYES              6
#define IDNO               7

#define DT_LEFT       0x0000
#define DT_CENTER     0x0001
#define DT_RIGHT      0x0002
#define DT_VCENTER    0x0004
#define DT_WORDBREAK  0x0010
#define DT_SINGLELINE 0x0020
#define DT_NOCLIP     0x0100
#define DT_CALCRECT   0x0400
#define DT_TOP        0x0000
#define DT_BOTTOM     0x0008

#define TRANSPARENT   1
#define OPAQUE        2

#define CF_TEXT         1
#define SM_CXSCREEN     0
#define SM_CYSCREEN     1
#define SM_CXVSCROLL    2
#define SM_CYVSCROLL    3
#define SM_CYCAPTION    4
#define SM_CXBORDER     5
#define SM_CYBORDER     6
#define SM_CXICON        11
#define SM_CYICON        12

#define VK_LBUTTON  0x01
#define VK_RBUTTON  0x02
#define VK_BACK     0x08
#define VK_TAB      0x09
#define VK_RETURN   0x0D
#define VK_SHIFT    0x10
#define VK_CONTROL  0x11
#define VK_MENU     0x12
#define VK_ESCAPE   0x1B
#define VK_SPACE    0x20
#define VK_LEFT     0x25
#define VK_UP       0x26
#define VK_RIGHT    0x27
#define VK_DOWN     0x28
#define VK_DELETE   0x2E

#define COLOR_BTNFACE      15
#define COLOR_WINDOW       5
#define COLOR_WINDOWTEXT   8
#define COLOR_CAPTIONTEXT  9
#define COLOR_ACTIVECAPTION 2

/* ---------------- window manager structures ---------------- */
typedef struct wtimer {
    struct wtimer *next;
    u32 hwnd;
    u32 id;
    u32 interval;
    u32 last;
    int used;
} wtimer_t;

typedef struct wmsg {
    u32 hwnd;
    u32 message;
    u32 wParam;
    s32 lParam;
    u32 time;
    int x, y;
} wmsg_t;

typedef struct window {
    u32 hwnd;            /* nonzero handle */
    int used;
    int is_desktop;
    char cls[32];
    char title[160];
    int x, y, w, h;      /* outer window rectangle */
    int cx, cy;          /* client area size */
    u32 style;
    u32 exstyle;
    u32 proc;            /* app WNDPROC */
    u32 parent;
    int id;              /* control id */
    int visible;
    int minimized;
    int enabled;
    int focused;         /* has keyboard focus (for edit/button) */
    int modal;           /* modal dialog (message box) */
    /* edit control state */
    char *text;          /* for edit controls / window text */
    int text_cap, text_len;
    int caret;
    int hscroll, vscroll; /* scroll offsets in px */
    int button_down;
    int checked;
    struct window *next;
    struct window *child;      /* first child window */
    struct window *sibling;    /* next sibling under same parent */
    u32 userdata;
    int userdata2;
    void *paint_dc;
} window_t;

#define MAX_WINDOWS 128
#define GUI_DESKTOP ((window_t*)0)

extern window_t *win_start;
extern window_t *win_active;
extern int gui_running;

void gui_init(void);
window_t *gui_find_window(u32 hwnd);
window_t *win_create(const char *cls, const char *title, u32 style, int x, int y, int w, int h,
                     u32 parent_hwnd, u32 proc, int id, u32 exstyle);
void win_destroy(window_t *w);
void win_invalidate(window_t *w);
void win_set_title(window_t *w, const char *title);
void win_draw_window(window_t *w);
void gui_repaint_all(void);
int gui_post_message(u32 hwnd, u32 msg, u32 wparam, s32 lparam);
void gui_close_all_app_windows(void);
void gui_cursor_tick(void);
void gui_main_loop(void);
int gui_message_box(const char *text, const char *caption, u32 type);
u32 gui_send_message(u32 hwnd, u32 msg, u32 wparam, s32 lparam);
int gui_post_message(u32 hwnd, u32 msg, u32 wparam, s32 lparam);
void gui_show_desktop(void);
void gui_taskbar_click(int x, int y);
void gui_set_focus(window_t *w);
window_t *win_from_hwnd(u32 hwnd);
int win_client_x(window_t *w);
int win_client_y(window_t *w);
void win_edit_insert(window_t *w, char c);
int win_edit_key(window_t *w, int vk);
extern int mouse_x, mouse_y, mouse_buttons;
extern int mouse_delta_x, mouse_delta_y;

/* libc-ish helpers implemented in kmain.c */
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strcpy(char *d, const char *s);
char *strncpy(char *d, const char *s, size_t n);
char *strcat(char *d, const char *s);
char *strchr(const char *s, int c);

/* message queues (one per thread) */
void msg_init(void);
int msg_post(u32 hwnd, u32 msg, u32 wparam, s32 lparam);
int msg_get(wmsg_t *out, u32 hwnd, u32 min, u32 max, int remove, int block);
int msg_peek(wmsg_t *out, u32 hwnd, u32 min, u32 max, int remove);
void msg_post_quit(int code);
u32 gui_alloc_hwnd(void);
void gui_dispatch_paint(window_t *w);
void gui_input_pump(void);
void gui_start_menu(void);
window_t *gui_focused_child(void);
void gui_set_focus_child(window_t *c);
int is_cls(window_t *w, const char *cls);
int gdi_text_width(const char *s, int len);
void gdi_text(int x, int y, const char *s, int len, u32 fg, u32 bg, int opaque);
void gdi_line(int x1, int y1, int x2, int y2, u32 color, int width);
void gdi_reset_dc(void);
void win_edit_backspace(window_t *w);
void win_edit_delete(window_t *w);

typedef struct gdi_state {
    u32 text_color, bk_color; int bk_mode;
    u32 brush_color, pen_color; int pen_width;
    int pen_x, pen_y, has_clip;
    int clip_x, clip_y, clip_x2, clip_y2;
    int org_x, org_y;        /* DC origin: client (0,0) in screen coordinates */
} gdi_state_t;
#endif
