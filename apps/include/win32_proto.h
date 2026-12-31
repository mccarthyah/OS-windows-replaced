/* AUTO-GENERATED from tools/winapi_spec.py - do not edit */
#ifndef WIN32_PROTO_H
#define WIN32_PROTO_H
#ifndef WINAPI
#define WINAPI __attribute__((stdcall))
#endif
typedef unsigned int DWORD; typedef unsigned short WORD; typedef unsigned char BYTE;
typedef unsigned int UINT; typedef int BOOL; typedef unsigned int WPARAM; typedef unsigned int LPARAM;
typedef int LONG; typedef int INT; typedef signed int s32; typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8; typedef short s16;
typedef unsigned int UINT_PTR; typedef void* HANDLE; typedef void* HWND; typedef void* HDC; typedef void* HBRUSH;
typedef void* HPEN; typedef void* HGDIOBJ; typedef void* HINSTANCE; typedef void* HMODULE; typedef void* HGLOBAL;
typedef void* HLOCAL; typedef void* LPVOID; typedef const char* LPCSTR; typedef char* LPSTR;
typedef unsigned int COLORREF; typedef int LRESULT; typedef void* HDESK;
typedef LRESULT (WINAPI *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct { LONG x, y; } POINT;
typedef struct { LONG left, top, right, bottom; } RECT;
typedef struct { UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;
#define TRUE 1
#define FALSE 0
#define NULL ((void*)0)
#define WM_CHAR 0x0102
#define WM_PAINT 0x000F
#define WM_CLOSE 0x0010
#define WM_DESTROY 0x0002
#define WM_COMMAND 0x0111
#define WM_KEYDOWN 0x0100
#define WM_SIZE 0x0005
#define WM_LBUTTONDOWN 0x0201
#define WM_RBUTTONDOWN 0x0204
#define WM_MOUSEMOVE 0x0200
#define WS_OVERLAPPED 0
#define WS_CAPTION 0x00C00000
#define WS_BORDER 0x00800000
#define WS_VISIBLE 0x10000000
#define WS_CHILD 0x40000000
#define ES_MULTILINE 4
#define ES_AUTOVSCROLL 0x40
#define ES_AUTOHSCROLL 0x80
#define SW_SHOW 5
#define PS_SOLID 0
#define TRANSPARENT 1
#define OPAQUE 2
#define IDOK 1
#define IDCANCEL 2
#define DT_LEFT 0
#define DT_CENTER 1
#define DT_RIGHT 2
void WINAPI ExitProcess(UINT uExitCode);
u32 WINAPI GetTickCount(void);
void WINAPI Sleep(DWORD dwMilliseconds);
u32 WINAPI GetLastError(void);
void WINAPI SetLastError(DWORD dwErrCode);
char* WINAPI GetCommandLineA(void);
int WINAPI lstrlenA(const char *s);
char* WINAPI lstrcpyA(char *d, const char *s);
char* WINAPI lstrcpynA(char *d, const char *s, int n);
char* WINAPI lstrcatA(char *d, const char *s);
int WINAPI lstrcmpA(const char *a, const char *b);
int WINAPI lstrcmpiA(const char *a, const char *b);
void* WINAPI GlobalAlloc(UINT flags, DWORD size);
void* WINAPI GlobalFree(void *p);
void* WINAPI LocalAlloc(UINT flags, UINT size);
void* WINAPI LocalFree(void *p);
void* WINAPI GetProcessHeap(void);
void* WINAPI HeapAlloc(void *h, DWORD flags, DWORD size);
int WINAPI HeapFree(void *h, DWORD flags, void *p);
void* WINAPI HeapReAlloc(void *h, DWORD flags, void *p, DWORD size);
void* WINAPI CreateFileA(const char *name, DWORD access, DWORD share, void *sec, DWORD disp, DWORD flags, void *templ);
int WINAPI ReadFile(void *h, void *buf, DWORD n, DWORD *read, void *ovl);
int WINAPI WriteFile(void *h, const void *buf, DWORD n, DWORD *written, void *ovl);
int WINAPI CloseHandle(void *h);
u32 WINAPI GetFileSize(void *h, DWORD *hi);
u32 WINAPI SetFilePointer(void *h, s32 dist, s32 *hi, DWORD method);
void* WINAPI GetModuleHandleA(const char *name);
void* WINAPI LoadLibraryA(const char *name);
void* WINAPI GetProcAddress(void *mod, const char *name);
void WINAPI ExitThread(DWORD code);
u32 WINAPI GetCurrentThreadId(void);
u32 WINAPI GetCurrentProcessId(void);
void* WINAPI GetCurrentProcess(void);
void* WINAPI VirtualAlloc(void *addr, DWORD size, DWORD type, DWORD prot);
int WINAPI VirtualFree(void *addr, DWORD size, DWORD type);
int WINAPI DeleteFileA(const char *name);
void WINAPI GetSystemTimeAsFileTime(void *ft);
void* WINAPI FindResourceW(void *inst, const void *name, const void *type);
void* WINAPI LoadResource(void *inst, void *res);
void* WINAPI LockResource(void *res);
int WINAPI lstrlenW(const void *s);
void* WINAPI lstrcpyW(void *d, const void *s);
u32 WINAPI GetModuleFileNameA(void *inst, char *buf, u32 n);
void WINAPI GetStartupInfoA(void *si);
int WINAPI GetPrivateProfileIntW(const void *app, const void *key, int def, const void *file);
u32 WINAPI GetPrivateProfileStringW(const void *app, const void *key, const void *def, void *buf, u32 n, const void *file);
void WINAPI OutputDebugStringA(const char *s);
int WINAPI MessageBoxA(void *hwnd, const char *text, const char *cap, UINT type);
u16 WINAPI RegisterClassA(const void *wc);
u16 WINAPI RegisterClassExA(const void *wc);
void* WINAPI CreateWindowExA(DWORD ex, const char *cls, const char *title, DWORD style, int x, int y, int w, int h, void *parent, void *menu, void *inst, void *param);
int WINAPI ShowWindow(void *hwnd, int cmd);
int WINAPI UpdateWindow(void *hwnd);
int WINAPI DestroyWindow(void *hwnd);
int WINAPI GetMessageA(void *msg, void *hwnd, UINT min, UINT max);
int WINAPI PeekMessageA(void *msg, void *hwnd, UINT min, UINT max, UINT remove);
int WINAPI TranslateMessage(const void *msg);
u32 WINAPI DispatchMessageA(const void *msg);
void WINAPI PostQuitMessage(int code);
int WINAPI PostMessageA(void *hwnd, UINT msg, u32 w, u32 l);
u32 WINAPI SendMessageA(void *hwnd, UINT msg, u32 w, u32 l);
u32 WINAPI DefWindowProcA(void *hwnd, UINT msg, u32 w, u32 l);
int WINAPI InvalidateRect(void *hwnd, const void *rect, int erase);
int WINAPI GetClientRect(void *hwnd, void *rect);
int WINAPI GetWindowRect(void *hwnd, void *rect);
int WINAPI SetWindowTextA(void *hwnd, const char *text);
int WINAPI GetWindowTextA(void *hwnd, char *buf, int max);
u32 WINAPI SetTimer(void *hwnd, u32 id, UINT ms, void *proc);
int WINAPI KillTimer(void *hwnd, u32 id);
s16 WINAPI GetKeyState(int vk);
s16 WINAPI GetAsyncKeyState(int vk);
int WINAPI GetSystemMetrics(int idx);
void* WINAPI BeginPaint(void *hwnd, void *ps);
int WINAPI EndPaint(void *hwnd, const void *ps);
void* WINAPI GetDC(void *hwnd);
int WINAPI ReleaseDC(void *hwnd, void *hdc);
void* WINAPI LoadCursorA(void *inst, const char *name);
void* WINAPI LoadIconA(void *inst, const char *name);
void* WINAPI SetFocus(void *hwnd);
void* WINAPI GetFocus(void);
int WINAPI IsWindowVisible(void *hwnd);
int WINAPI MoveWindow(void *hwnd, int x, int y, int w, int h, int repaint);
int WINAPI SetForegroundWindow(void *hwnd);
void* WINAPI SetCapture(void *hwnd);
int WINAPI ReleaseCapture(void);
void* WINAPI GetCapture(void);
void* WINAPI SetCursor(void *cur);
int WINAPI GetCursorPos(void *pt);
int WINAPI SetCursorPos(int x, int y);
u32 WINAPI GetWindowLongA(void *hwnd, int idx);
u32 WINAPI SetWindowLongA(void *hwnd, int idx, u32 val);
int WINAPI SetWindowPos(void *hwnd, void *after, int x, int y, int cx, int cy, UINT flags);
int WINAPI IsWindow(void *hwnd);
int WINAPI FillRect(void *hdc, const void *rect, void *brush);
int WINAPI DrawTextA(void *hdc, const char *text, int len, void *rect, UINT fmt);
void* WINAPI GetDesktopWindow(void);
int WINAPI EnableWindow(void *hwnd, int enable);
int WINAPI SetLayeredWindowAttributes(void *hwnd, u32 key, u8 alpha, u32 flags);
u16 WINAPI RegisterClassW(const void *wc);
void* WINAPI CreateWindowExW(u32 ex, const void *cls, const void *title, u32 style, int x, int y, int w, int h, void *parent, void *menu, void *inst, void *param);
u32 WINAPI DefWindowProcW(void *hwnd, u32 msg, u32 w, s32 l);
int WINAPI MessageBoxW(void *hwnd, const void *text, const void *cap, u32 type);
void* WINAPI LoadIconW(void *inst, const void *name);
void* WINAPI LoadCursorW(void *inst, const void *name);
void* WINAPI LoadMenuW(void *inst, const void *name);
void* WINAPI LoadAcceleratorsW(void *inst, const void *name);
int WINAPI LoadStringW(void *inst, u32 id, void *buf, int max);
int WINAPI GetMessageW(void *msg, void *hwnd, u32 min, u32 max);
int WINAPI PeekMessageW(void *msg, void *hwnd, u32 min, u32 max, u32 remove);
u32 WINAPI DispatchMessageW(const void *msg);
int WINAPI TranslateAcceleratorW(void *hwnd, void *accel, const void *msg);
int WINAPI SetDlgItemTextW(void *dlg, int id, const void *text);
u32 WINAPI GetDlgItemTextW(void *dlg, int id, void *buf, int max);
int WINAPI SetDlgItemInt(void *dlg, int id, u32 val, int sign);
u32 WINAPI GetDlgItemInt(void *dlg, int id, void *ok, int sign);
void* WINAPI GetDlgItem(void *dlg, int id);
int WINAPI DialogBoxParamW(void *inst, const void *tmpl, void *parent, void *proc, u32 param);
int WINAPI EndDialog(void *dlg, int result);
int WINAPI GetMenuItemRect(void *hwnd, void *menu, u32 item, void *rect);
int WINAPI MapWindowPoints(void *from, void *to, void *pts, u32 n);
int WINAPI PtInRect(const void *rect, u32 x, u32 y);
int WINAPI SetRect(void *rect, int l, int t, int r, int b);
int WINAPI ShellAboutW(void *hwnd, const void *app, const void *other, void *icon);
int WINAPI WinHelpW(void *hwnd, const void *file, u32 cmd, u32 param);
int WINAPI SetMenu(void *hwnd, void *menu);
u32 WINAPI CheckMenuItem(void *menu, u32 id, u32 check);
int WINAPI PostMessageW(void *hwnd, u32 msg, u32 w, s32 l);
u32 WINAPI SendMessageW(void *hwnd, u32 msg, u32 w, s32 l);
int WINAPI wsprintfW(void *buf, const void *fmt, ...);
int WINAPI Rectangle(void *hdc, int l, int t, int r, int b);
int WINAPI Ellipse(void *hdc, int l, int t, int r, int b);
int WINAPI MoveToEx(void *hdc, int x, int y, void *old);
int WINAPI LineTo(void *hdc, int x, int y);
u32 WINAPI SetPixel(void *hdc, int x, int y, u32 color);
u32 WINAPI GetPixel(void *hdc, int x, int y);
int WINAPI TextOutA(void *hdc, int x, int y, const char *s, int len);
u32 WINAPI SetTextColor(void *hdc, u32 color);
u32 WINAPI SetBkColor(void *hdc, u32 color);
int WINAPI SetBkMode(void *hdc, int mode);
void* WINAPI CreateSolidBrush(u32 color);
void* WINAPI CreatePen(int style, int width, u32 color);
int WINAPI DeleteObject(void *obj);
void* WINAPI GetStockObject(int idx);
void* WINAPI SelectObject(void *hdc, void *obj);
int WINAPI BitBlt(void *dst, int x, int y, int w, int h, void *src, int sx, int sy, u32 rop);
void* WINAPI CreateCompatibleDC(void *hdc);
int WINAPI DeleteDC(void *hdc);
void* WINAPI CreateBitmap(int w, int h, UINT planes, UINT bpp, const void *bits);
int WINAPI GetTextExtentPoint32A(void *hdc, const char *s, int len, void *size);
int WINAPI PatBlt(void *hdc, int x, int y, int w, int h, u32 rop);
int WINAPI SetViewportOrgEx(void *hdc, int x, int y, void *old);
void* WINAPI CreateCompatibleBitmap(void *hdc, int w, int h);
int WINAPI SetDIBitsToDevice(void *hdc, int x, int y, u32 w, u32 h, u32 sx, u32 sy, u32 start, u32 lines, const void *bits, const void *info, u32 use);
int WINAPI SetROP2(void *hdc, int mode);
int WINAPI GetDeviceCaps(void *hdc, int idx);
u32 WINAPI GetLayout(void *hdc);
u32 WINAPI SetLayout(void *hdc, u32 layout);
u32 WINAPI RegOpenKeyExA(u32 hkey, const char *sub, u32 opt, u32 sam, void *out);
u32 WINAPI RegQueryValueExA(u32 hkey, const char *name, void *res, void *type, void *data, void *cb);
u32 WINAPI RegQueryValueExW(u32 hkey, const void *name, void *res, void *type, void *data, void *cb);
u32 WINAPI RegSetValueExW(u32 hkey, const void *name, u32 res, u32 type, const void *data, u32 cb);
u32 WINAPI RegCreateKeyExW(u32 hkey, const void *sub, u32 res, void *cls, u32 opt, u32 sam, void *sec, void *out, void *disp);
u32 WINAPI RegCloseKey(u32 hkey);
u32 WINAPI _controlfp(u32 new, u32 mask);
void WINAPI __set_app_type(int t);
void* WINAPI __p__fmode(void);
void* WINAPI __p__commode(void);
void WINAPI _adjust_fdiv(void);
void WINAPI __setusermatherr(void *f);
void WINAPI _initterm(void **a, void **b);
void WINAPI __getmainargs(void *argc, void *argv, void *env, int glob, void *start);
void* WINAPI _acmdln(void);
int WINAPI _except_handler3(void);
int WINAPI _XcptFilter(u32 code, void *info);
void WINAPI exit(int code);
void WINAPI _exit(int code);
void WINAPI _cexit(void);
void WINAPI _c_exit(void);
void WINAPI srand(u32 seed);
int WINAPI rand(void);
int WINAPI InitCommonControlsEx(const void *icc);
int WINAPI PlaySoundW(const void *snd, void *hmod, u32 flags);
#endif
