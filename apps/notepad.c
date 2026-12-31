/* Notepad - a Win32-style text editor for OS-windows-replaced.
 * Built against the kernel's user32/gdi32/kernel32 API. */
#include "include/win32_proto.h"
#define ID_BTN_NEW 102
#define ID_BTN_OPEN 103
#define ID_BTN_SAVE 104
#define ID_BTN_ABOUT 105
#define ID_EDIT 101
#define ID_BTN_NEWGAME 201




/* kernel32 exports not in win32_proto.h helpers */
static void *g_edit_hwnd = 0;
static char *edit_buf = 0;
static int edit_cap = 4096;
static char file_name[64];
static char app_title[128];
static char *get_text_ptr(void) { return edit_buf; }

static int xstrlen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void xstrcpy(char *d, const char *s) { while ((*d++ = *s++)) {} }
static void xstrncpy(char *d, const char *s, int n) { int i = 0; for (; i < n-1 && s[i]; i++) d[i] = s[i]; d[i] = 0; }
static int xstreq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

static void load_file(HWND hwndMain)
{
    HANDLE h = CreateFileA(file_name, 0x80000000, 0, 0, 3, 0, 0);
    if ((int)h == -1) {
        MessageBoxA(0, "Could not open the file.", "Notepad", 0x30);
        return;
    }
    DWORD sz = GetFileSize(h, 0);
    if ((int)sz > edit_cap - 1) sz = edit_cap - 1;
    DWORD got = 0;
    ReadFile(h, edit_buf, sz, &got, 0);
    edit_buf[got] = 0;
    CloseHandle(h);
    SetWindowTextA(g_edit_hwnd, edit_buf);
    xstrcpy(app_title, file_name);
    xstrcpy(app_title + xstrlen(app_title), " - Notepad");
    SetWindowTextA(hwndMain, app_title);
}

static LRESULT WINAPI main_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND: {
        int id = (int)(wp & 0xFFFF);
        if (id == ID_BTN_NEW) {
            edit_buf[0] = 0;
            SetWindowTextA(g_edit_hwnd, edit_buf);
        } else if (id == ID_BTN_OPEN) {
            load_file(hwnd);
        } else if (id == ID_BTN_SAVE) {
            GetWindowTextA(g_edit_hwnd, edit_buf, edit_cap);
            MessageBoxA(hwnd, "Saved to memory (ramdisk is read-only).", "Notepad", 0x40);
        } else if (id == ID_BTN_ABOUT) {
            MessageBoxA(hwnd, "Notepad for OS-windows-replaced\nA tiny Win32-style text editor running on a custom kernel.", "About Notepad", 0x40);
        }
        return 0;
    }
    case WM_SIZE: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        int w = rc.right - rc.left, h = rc.bottom - rc.top;
        MoveWindow((HANDLE)0x1, 0, 0, 0, 0, 0);
        /* children keep static positions set at creation; edit fills the rest */
        HWND ed = (HWND)g_edit_hwnd;
        MoveWindow(ed, 6, 32, w - 12, h - 38, 1);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static LRESULT WINAPI edit_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_CHAR) {
        /* OS inserts the character into the control's buffer; sync our copy */
        char c = (char)wp;
        if (c == '\r') c = '\n';
        int len = GetWindowTextA(hwnd, edit_buf, edit_cap);
        if (len < edit_cap - 2) {
            edit_buf[len] = c;
            edit_buf[len+1] = 0;
            SetWindowTextA(hwnd, edit_buf);
        }
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

void main(void)
{
    edit_buf = (char*)GlobalAlloc(0x40, 8192);
    if (!edit_buf) return;
    edit_buf[0] = 0;
    xstrcpy(file_name, "readme.txt");
    xstrcpy(app_title, "Untitled - Notepad");

    struct wc_a {
        UINT style; WNDPROC lpfnWndProc; int cbClsExtra; int cbWndExtra;
        HINSTANCE hInstance; void *hIcon; void *hCursor; void *hbrBackground;
        LPCSTR lpszMenuName; LPCSTR lpszClassName;
    } wc;
    wc.style = 0; wc.lpfnWndProc = main_proc; wc.cbClsExtra = 0; wc.cbWndExtra = 0;
    wc.hInstance = (HINSTANCE)0x400000; wc.hIcon = 0; wc.hCursor = 0; wc.hbrBackground = 0;
    wc.lpszMenuName = 0; wc.lpszClassName = "NotepadClass";
    RegisterClassA(&wc);
    wc.lpfnWndProc = edit_proc;
    wc.lpszClassName = "Edit";
    RegisterClassA(&wc);

    HWND hwndMain = (HWND)CreateWindowExA(0, "NotepadClass", app_title,
        WS_OVERLAPPED | WS_CAPTION | WS_BORDER | WS_VISIBLE,
        60, 40, 620, 440, 0, 0, 0, 0);
    if (!hwndMain) return;

    CreateWindowExA(0, "BUTTON", "New",   WS_CHILD | WS_VISIBLE, 6, 4, 70, 22, hwndMain, 0, 0, (void*)ID_BTN_NEW);
    CreateWindowExA(0, "BUTTON", "Open",  WS_CHILD | WS_VISIBLE, 82, 4, 70, 22, hwndMain, 0, 0, (void*)ID_BTN_OPEN);
    CreateWindowExA(0, "BUTTON", "Save",  WS_CHILD | WS_VISIBLE, 158, 4, 70, 22, hwndMain, 0, 0, (void*)ID_BTN_SAVE);
    CreateWindowExA(0, "BUTTON", "About", WS_CHILD | WS_VISIBLE, 234, 4, 70, 22, hwndMain, 0, 0, (void*)ID_BTN_ABOUT);

    g_edit_hwnd = CreateWindowExA(0, "EDIT", "",
        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
        6, 32, 600, 395, hwndMain, 0, 0, (void*)ID_EDIT);
    if (!g_edit_hwnd) return;
    SetWindowLongA(g_edit_hwnd, -12, ID_EDIT);   /* GWLP_ID */

    load_file(hwndMain);
    SetFocus(g_edit_hwnd);
    ShowWindow(hwndMain, SW_SHOW);
    UpdateWindow(hwndMain);

    MSG msg;
    while (GetMessageA(&msg, 0, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}
