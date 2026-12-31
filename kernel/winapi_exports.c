/* AUTO-GENERATED from tools/winapi_spec.py - do not edit */
#include "types.h"
#define WINAPI __attribute__((stdcall))
typedef u32 (WINAPI *winapi_proc)(void);
struct winapi_export { const char *dll; const char *name; winapi_proc fn; };
extern u32 WINAPI win32_ExitProcess(u32);
extern u32 WINAPI win32_GetTickCount();
extern u32 WINAPI win32_Sleep(u32);
extern u32 WINAPI win32_GetLastError();
extern u32 WINAPI win32_SetLastError(u32);
extern u32 WINAPI win32_GetCommandLineA();
extern u32 WINAPI win32_lstrlenA(u32);
extern u32 WINAPI win32_lstrcpyA(u32, u32);
extern u32 WINAPI win32_lstrcpynA(u32, u32, u32);
extern u32 WINAPI win32_lstrcatA(u32, u32);
extern u32 WINAPI win32_lstrcmpA(u32, u32);
extern u32 WINAPI win32_lstrcmpiA(u32, u32);
extern u32 WINAPI win32_GlobalAlloc(u32, u32);
extern u32 WINAPI win32_GlobalFree(u32);
extern u32 WINAPI win32_LocalAlloc(u32, u32);
extern u32 WINAPI win32_LocalFree(u32);
extern u32 WINAPI win32_GetProcessHeap();
extern u32 WINAPI win32_HeapAlloc(u32, u32, u32);
extern u32 WINAPI win32_HeapFree(u32, u32, u32);
extern u32 WINAPI win32_HeapReAlloc(u32, u32, u32, u32);
extern u32 WINAPI win32_CreateFileA(u32, u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_ReadFile(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_WriteFile(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_CloseHandle(u32);
extern u32 WINAPI win32_GetFileSize(u32, u32);
extern u32 WINAPI win32_SetFilePointer(u32, u32, u32, u32);
extern u32 WINAPI win32_GetModuleHandleA(u32);
extern u32 WINAPI win32_LoadLibraryA(u32);
extern u32 WINAPI win32_GetProcAddress(u32, u32);
extern u32 WINAPI win32_ExitThread(u32);
extern u32 WINAPI win32_GetCurrentThreadId();
extern u32 WINAPI win32_GetCurrentProcessId();
extern u32 WINAPI win32_GetCurrentProcess();
extern u32 WINAPI win32_VirtualAlloc(u32, u32, u32, u32);
extern u32 WINAPI win32_VirtualFree(u32, u32, u32);
extern u32 WINAPI win32_DeleteFileA(u32);
extern u32 WINAPI win32_GetSystemTimeAsFileTime(u32);
extern u32 WINAPI win32_MessageBoxA(u32, u32, u32, u32);
extern u32 WINAPI win32_RegisterClassA(u32);
extern u32 WINAPI win32_RegisterClassExA(u32);
extern u32 WINAPI win32_CreateWindowExA(u32, u32, u32, u32, u32, u32, u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_ShowWindow(u32, u32);
extern u32 WINAPI win32_UpdateWindow(u32);
extern u32 WINAPI win32_DestroyWindow(u32);
extern u32 WINAPI win32_GetMessageA(u32, u32, u32, u32);
extern u32 WINAPI win32_PeekMessageA(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_TranslateMessage(u32);
extern u32 WINAPI win32_DispatchMessageA(u32);
extern u32 WINAPI win32_PostQuitMessage(u32);
extern u32 WINAPI win32_PostMessageA(u32, u32, u32, u32);
extern u32 WINAPI win32_SendMessageA(u32, u32, u32, u32);
extern u32 WINAPI win32_DefWindowProcA(u32, u32, u32, u32);
extern u32 WINAPI win32_InvalidateRect(u32, u32, u32);
extern u32 WINAPI win32_GetClientRect(u32, u32);
extern u32 WINAPI win32_GetWindowRect(u32, u32);
extern u32 WINAPI win32_SetWindowTextA(u32, u32);
extern u32 WINAPI win32_GetWindowTextA(u32, u32, u32);
extern u32 WINAPI win32_SetTimer(u32, u32, u32, u32);
extern u32 WINAPI win32_KillTimer(u32, u32);
extern u32 WINAPI win32_GetKeyState(u32);
extern u32 WINAPI win32_GetAsyncKeyState(u32);
extern u32 WINAPI win32_GetSystemMetrics(u32);
extern u32 WINAPI win32_BeginPaint(u32, u32);
extern u32 WINAPI win32_EndPaint(u32, u32);
extern u32 WINAPI win32_GetDC(u32);
extern u32 WINAPI win32_ReleaseDC(u32, u32);
extern u32 WINAPI win32_LoadCursorA(u32, u32);
extern u32 WINAPI win32_LoadIconA(u32, u32);
extern u32 WINAPI win32_SetFocus(u32);
extern u32 WINAPI win32_GetFocus();
extern u32 WINAPI win32_IsWindowVisible(u32);
extern u32 WINAPI win32_MoveWindow(u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_SetForegroundWindow(u32);
extern u32 WINAPI win32_SetCapture(u32);
extern u32 WINAPI win32_ReleaseCapture();
extern u32 WINAPI win32_GetCapture();
extern u32 WINAPI win32_SetCursor(u32);
extern u32 WINAPI win32_GetCursorPos(u32);
extern u32 WINAPI win32_SetCursorPos(u32, u32);
extern u32 WINAPI win32_GetWindowLongA(u32, u32);
extern u32 WINAPI win32_SetWindowLongA(u32, u32, u32);
extern u32 WINAPI win32_SetWindowPos(u32, u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_IsWindow(u32);
extern u32 WINAPI win32_FillRect(u32, u32, u32);
extern u32 WINAPI win32_DrawTextA(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_GetDesktopWindow();
extern u32 WINAPI win32_EnableWindow(u32, u32);
extern u32 WINAPI win32_SetLayeredWindowAttributes(u32, u32, u32, u32);
extern u32 WINAPI win32_Rectangle(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_Ellipse(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_MoveToEx(u32, u32, u32, u32);
extern u32 WINAPI win32_LineTo(u32, u32, u32);
extern u32 WINAPI win32_SetPixel(u32, u32, u32, u32);
extern u32 WINAPI win32_GetPixel(u32, u32, u32);
extern u32 WINAPI win32_TextOutA(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_SetTextColor(u32, u32);
extern u32 WINAPI win32_SetBkColor(u32, u32);
extern u32 WINAPI win32_SetBkMode(u32, u32);
extern u32 WINAPI win32_CreateSolidBrush(u32);
extern u32 WINAPI win32_CreatePen(u32, u32, u32);
extern u32 WINAPI win32_DeleteObject(u32);
extern u32 WINAPI win32_GetStockObject(u32);
extern u32 WINAPI win32_SelectObject(u32, u32);
extern u32 WINAPI win32_BitBlt(u32, u32, u32, u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_CreateCompatibleDC(u32);
extern u32 WINAPI win32_DeleteDC(u32);
extern u32 WINAPI win32_CreateBitmap(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_GetTextExtentPoint32A(u32, u32, u32, u32);
extern u32 WINAPI win32_PatBlt(u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_SetViewportOrgEx(u32, u32, u32, u32);
const struct winapi_export winapi_exports[] = {
    { "kernel32.dll", "ExitProcess", (winapi_proc)win32_ExitProcess },
    { "kernel32.dll", "GetTickCount", (winapi_proc)win32_GetTickCount },
    { "kernel32.dll", "Sleep", (winapi_proc)win32_Sleep },
    { "kernel32.dll", "GetLastError", (winapi_proc)win32_GetLastError },
    { "kernel32.dll", "SetLastError", (winapi_proc)win32_SetLastError },
    { "kernel32.dll", "GetCommandLineA", (winapi_proc)win32_GetCommandLineA },
    { "kernel32.dll", "lstrlenA", (winapi_proc)win32_lstrlenA },
    { "kernel32.dll", "lstrcpyA", (winapi_proc)win32_lstrcpyA },
    { "kernel32.dll", "lstrcpynA", (winapi_proc)win32_lstrcpynA },
    { "kernel32.dll", "lstrcatA", (winapi_proc)win32_lstrcatA },
    { "kernel32.dll", "lstrcmpA", (winapi_proc)win32_lstrcmpA },
    { "kernel32.dll", "lstrcmpiA", (winapi_proc)win32_lstrcmpiA },
    { "kernel32.dll", "GlobalAlloc", (winapi_proc)win32_GlobalAlloc },
    { "kernel32.dll", "GlobalFree", (winapi_proc)win32_GlobalFree },
    { "kernel32.dll", "LocalAlloc", (winapi_proc)win32_LocalAlloc },
    { "kernel32.dll", "LocalFree", (winapi_proc)win32_LocalFree },
    { "kernel32.dll", "GetProcessHeap", (winapi_proc)win32_GetProcessHeap },
    { "kernel32.dll", "HeapAlloc", (winapi_proc)win32_HeapAlloc },
    { "kernel32.dll", "HeapFree", (winapi_proc)win32_HeapFree },
    { "kernel32.dll", "HeapReAlloc", (winapi_proc)win32_HeapReAlloc },
    { "kernel32.dll", "CreateFileA", (winapi_proc)win32_CreateFileA },
    { "kernel32.dll", "ReadFile", (winapi_proc)win32_ReadFile },
    { "kernel32.dll", "WriteFile", (winapi_proc)win32_WriteFile },
    { "kernel32.dll", "CloseHandle", (winapi_proc)win32_CloseHandle },
    { "kernel32.dll", "GetFileSize", (winapi_proc)win32_GetFileSize },
    { "kernel32.dll", "SetFilePointer", (winapi_proc)win32_SetFilePointer },
    { "kernel32.dll", "GetModuleHandleA", (winapi_proc)win32_GetModuleHandleA },
    { "kernel32.dll", "LoadLibraryA", (winapi_proc)win32_LoadLibraryA },
    { "kernel32.dll", "GetProcAddress", (winapi_proc)win32_GetProcAddress },
    { "kernel32.dll", "ExitThread", (winapi_proc)win32_ExitThread },
    { "kernel32.dll", "GetCurrentThreadId", (winapi_proc)win32_GetCurrentThreadId },
    { "kernel32.dll", "GetCurrentProcessId", (winapi_proc)win32_GetCurrentProcessId },
    { "kernel32.dll", "GetCurrentProcess", (winapi_proc)win32_GetCurrentProcess },
    { "kernel32.dll", "VirtualAlloc", (winapi_proc)win32_VirtualAlloc },
    { "kernel32.dll", "VirtualFree", (winapi_proc)win32_VirtualFree },
    { "kernel32.dll", "DeleteFileA", (winapi_proc)win32_DeleteFileA },
    { "kernel32.dll", "GetSystemTimeAsFileTime", (winapi_proc)win32_GetSystemTimeAsFileTime },
    { "user32.dll", "MessageBoxA", (winapi_proc)win32_MessageBoxA },
    { "user32.dll", "RegisterClassA", (winapi_proc)win32_RegisterClassA },
    { "user32.dll", "RegisterClassExA", (winapi_proc)win32_RegisterClassExA },
    { "user32.dll", "CreateWindowExA", (winapi_proc)win32_CreateWindowExA },
    { "user32.dll", "ShowWindow", (winapi_proc)win32_ShowWindow },
    { "user32.dll", "UpdateWindow", (winapi_proc)win32_UpdateWindow },
    { "user32.dll", "DestroyWindow", (winapi_proc)win32_DestroyWindow },
    { "user32.dll", "GetMessageA", (winapi_proc)win32_GetMessageA },
    { "user32.dll", "PeekMessageA", (winapi_proc)win32_PeekMessageA },
    { "user32.dll", "TranslateMessage", (winapi_proc)win32_TranslateMessage },
    { "user32.dll", "DispatchMessageA", (winapi_proc)win32_DispatchMessageA },
    { "user32.dll", "PostQuitMessage", (winapi_proc)win32_PostQuitMessage },
    { "user32.dll", "PostMessageA", (winapi_proc)win32_PostMessageA },
    { "user32.dll", "SendMessageA", (winapi_proc)win32_SendMessageA },
    { "user32.dll", "DefWindowProcA", (winapi_proc)win32_DefWindowProcA },
    { "user32.dll", "InvalidateRect", (winapi_proc)win32_InvalidateRect },
    { "user32.dll", "GetClientRect", (winapi_proc)win32_GetClientRect },
    { "user32.dll", "GetWindowRect", (winapi_proc)win32_GetWindowRect },
    { "user32.dll", "SetWindowTextA", (winapi_proc)win32_SetWindowTextA },
    { "user32.dll", "GetWindowTextA", (winapi_proc)win32_GetWindowTextA },
    { "user32.dll", "SetTimer", (winapi_proc)win32_SetTimer },
    { "user32.dll", "KillTimer", (winapi_proc)win32_KillTimer },
    { "user32.dll", "GetKeyState", (winapi_proc)win32_GetKeyState },
    { "user32.dll", "GetAsyncKeyState", (winapi_proc)win32_GetAsyncKeyState },
    { "user32.dll", "GetSystemMetrics", (winapi_proc)win32_GetSystemMetrics },
    { "user32.dll", "BeginPaint", (winapi_proc)win32_BeginPaint },
    { "user32.dll", "EndPaint", (winapi_proc)win32_EndPaint },
    { "user32.dll", "GetDC", (winapi_proc)win32_GetDC },
    { "user32.dll", "ReleaseDC", (winapi_proc)win32_ReleaseDC },
    { "user32.dll", "LoadCursorA", (winapi_proc)win32_LoadCursorA },
    { "user32.dll", "LoadIconA", (winapi_proc)win32_LoadIconA },
    { "user32.dll", "SetFocus", (winapi_proc)win32_SetFocus },
    { "user32.dll", "GetFocus", (winapi_proc)win32_GetFocus },
    { "user32.dll", "IsWindowVisible", (winapi_proc)win32_IsWindowVisible },
    { "user32.dll", "MoveWindow", (winapi_proc)win32_MoveWindow },
    { "user32.dll", "SetForegroundWindow", (winapi_proc)win32_SetForegroundWindow },
    { "user32.dll", "SetCapture", (winapi_proc)win32_SetCapture },
    { "user32.dll", "ReleaseCapture", (winapi_proc)win32_ReleaseCapture },
    { "user32.dll", "GetCapture", (winapi_proc)win32_GetCapture },
    { "user32.dll", "SetCursor", (winapi_proc)win32_SetCursor },
    { "user32.dll", "GetCursorPos", (winapi_proc)win32_GetCursorPos },
    { "user32.dll", "SetCursorPos", (winapi_proc)win32_SetCursorPos },
    { "user32.dll", "GetWindowLongA", (winapi_proc)win32_GetWindowLongA },
    { "user32.dll", "SetWindowLongA", (winapi_proc)win32_SetWindowLongA },
    { "user32.dll", "SetWindowPos", (winapi_proc)win32_SetWindowPos },
    { "user32.dll", "IsWindow", (winapi_proc)win32_IsWindow },
    { "user32.dll", "FillRect", (winapi_proc)win32_FillRect },
    { "user32.dll", "DrawTextA", (winapi_proc)win32_DrawTextA },
    { "user32.dll", "GetDesktopWindow", (winapi_proc)win32_GetDesktopWindow },
    { "user32.dll", "EnableWindow", (winapi_proc)win32_EnableWindow },
    { "user32.dll", "SetLayeredWindowAttributes", (winapi_proc)win32_SetLayeredWindowAttributes },
    { "gdi32.dll", "Rectangle", (winapi_proc)win32_Rectangle },
    { "gdi32.dll", "Ellipse", (winapi_proc)win32_Ellipse },
    { "gdi32.dll", "MoveToEx", (winapi_proc)win32_MoveToEx },
    { "gdi32.dll", "LineTo", (winapi_proc)win32_LineTo },
    { "gdi32.dll", "SetPixel", (winapi_proc)win32_SetPixel },
    { "gdi32.dll", "GetPixel", (winapi_proc)win32_GetPixel },
    { "gdi32.dll", "TextOutA", (winapi_proc)win32_TextOutA },
    { "gdi32.dll", "SetTextColor", (winapi_proc)win32_SetTextColor },
    { "gdi32.dll", "SetBkColor", (winapi_proc)win32_SetBkColor },
    { "gdi32.dll", "SetBkMode", (winapi_proc)win32_SetBkMode },
    { "gdi32.dll", "CreateSolidBrush", (winapi_proc)win32_CreateSolidBrush },
    { "gdi32.dll", "CreatePen", (winapi_proc)win32_CreatePen },
    { "gdi32.dll", "DeleteObject", (winapi_proc)win32_DeleteObject },
    { "gdi32.dll", "GetStockObject", (winapi_proc)win32_GetStockObject },
    { "gdi32.dll", "SelectObject", (winapi_proc)win32_SelectObject },
    { "gdi32.dll", "BitBlt", (winapi_proc)win32_BitBlt },
    { "gdi32.dll", "CreateCompatibleDC", (winapi_proc)win32_CreateCompatibleDC },
    { "gdi32.dll", "DeleteDC", (winapi_proc)win32_DeleteDC },
    { "gdi32.dll", "CreateBitmap", (winapi_proc)win32_CreateBitmap },
    { "gdi32.dll", "GetTextExtentPoint32A", (winapi_proc)win32_GetTextExtentPoint32A },
    { "gdi32.dll", "PatBlt", (winapi_proc)win32_PatBlt },
    { "gdi32.dll", "SetViewportOrgEx", (winapi_proc)win32_SetViewportOrgEx },
    { 0, 0, 0 }
};
const int winapi_export_count = 110;
static const unsigned char winapi_nargs_tbl[] = { 1, 0, 1, 0, 1, 0, 1, 2, 3, 2, 2, 2, 2, 1, 2, 1, 0, 3, 3, 4, 7, 5, 5, 1, 2, 4, 1, 1, 2, 1, 0, 0, 0, 4, 3, 1, 1, 4, 1, 1, 12, 2, 1, 1, 4, 5, 1, 1, 1, 4, 4, 4, 3, 2, 2, 2, 3, 4, 2, 1, 1, 1, 2, 2, 1, 2, 2, 2, 1, 0, 1, 6, 1, 1, 0, 0, 1, 1, 2, 2, 3, 7, 1, 3, 5, 0, 2, 4, 5, 5, 4, 3, 4, 3, 5, 2, 2, 2, 1, 3, 1, 1, 2, 9, 1, 1, 5, 4, 6, 4 };
u32 winapi_nargs_export(int i) { return (i >= 0 && i < winapi_export_count) ? winapi_nargs_tbl[i] : 0; }
