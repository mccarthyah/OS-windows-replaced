/* AUTO-GENERATED from tools/winapi_spec.py - do not edit */
#include "types.h"
#define WINAPI __attribute__((stdcall))
#define CDECL __attribute__((cdecl))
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
extern u32 WINAPI win32_FindResourceW(u32, u32, u32);
extern u32 WINAPI win32_LoadResource(u32, u32);
extern u32 WINAPI win32_LockResource(u32);
extern u32 WINAPI win32_lstrlenW(u32);
extern u32 WINAPI win32_lstrcpyW(u32, u32);
extern u32 WINAPI win32_GetModuleFileNameA(u32, u32, u32);
extern u32 WINAPI win32_GetStartupInfoA(u32);
extern u32 WINAPI win32_GetPrivateProfileIntW(u32, u32, u32, u32);
extern u32 WINAPI win32_GetPrivateProfileStringW(u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_OutputDebugStringA(u32);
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
extern u32 WINAPI win32_RegisterClassW(u32);
extern u32 WINAPI win32_CreateWindowExW(u32, u32, u32, u32, u32, u32, u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_DefWindowProcW(u32, u32, u32, u32);
extern u32 WINAPI win32_MessageBoxW(u32, u32, u32, u32);
extern u32 WINAPI win32_LoadIconW(u32, u32);
extern u32 WINAPI win32_LoadCursorW(u32, u32);
extern u32 WINAPI win32_LoadMenuW(u32, u32);
extern u32 WINAPI win32_LoadAcceleratorsW(u32, u32);
extern u32 WINAPI win32_LoadStringW(u32, u32, u32, u32);
extern u32 WINAPI win32_GetMessageW(u32, u32, u32, u32);
extern u32 WINAPI win32_PeekMessageW(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_DispatchMessageW(u32);
extern u32 WINAPI win32_TranslateAcceleratorW(u32, u32, u32);
extern u32 WINAPI win32_SetDlgItemTextW(u32, u32, u32);
extern u32 WINAPI win32_GetDlgItemTextW(u32, u32, u32, u32);
extern u32 WINAPI win32_SetDlgItemInt(u32, u32, u32, u32);
extern u32 WINAPI win32_GetDlgItemInt(u32, u32, u32, u32);
extern u32 WINAPI win32_GetDlgItem(u32, u32);
extern u32 WINAPI win32_DialogBoxParamW(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_EndDialog(u32, u32);
extern u32 WINAPI win32_GetMenuItemRect(u32, u32, u32, u32);
extern u32 WINAPI win32_MapWindowPoints(u32, u32, u32, u32);
extern u32 WINAPI win32_PtInRect(u32, u32, u32);
extern u32 WINAPI win32_SetRect(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_ShellAboutW(u32, u32, u32, u32);
extern u32 WINAPI win32_WinHelpW(u32, u32, u32, u32);
extern u32 WINAPI win32_SetMenu(u32, u32);
extern u32 WINAPI win32_CheckMenuItem(u32, u32, u32);
extern u32 WINAPI win32_PostMessageW(u32, u32, u32, u32);
extern u32 WINAPI win32_SendMessageW(u32, u32, u32, u32);
extern u32 CDECL win32_wsprintfW(u32, u32);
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
extern u32 WINAPI win32_CreateCompatibleBitmap(u32, u32, u32);
extern u32 WINAPI win32_SetDIBitsToDevice(u32, u32, u32, u32, u32, u32, u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_SetROP2(u32, u32);
extern u32 WINAPI win32_GetDeviceCaps(u32, u32);
extern u32 WINAPI win32_GetLayout(u32);
extern u32 WINAPI win32_SetLayout(u32, u32);
extern u32 WINAPI win32_RegOpenKeyExA(u32, u32, u32, u32, u32);
extern u32 WINAPI win32_RegQueryValueExA(u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_RegQueryValueExW(u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_RegSetValueExW(u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_RegCreateKeyExW(u32, u32, u32, u32, u32, u32, u32, u32, u32);
extern u32 WINAPI win32_RegCloseKey(u32);
extern u32 CDECL win32__controlfp(u32, u32);
extern u32 CDECL win32___set_app_type(u32);
extern u32 CDECL win32___p__fmode();
extern u32 CDECL win32___p__commode();
extern u32 CDECL win32__adjust_fdiv();
extern u32 CDECL win32___setusermatherr(u32);
extern u32 CDECL win32__initterm(u32, u32);
extern u32 CDECL win32___getmainargs(u32, u32, u32, u32, u32);
extern char *win32_data__acmdln;
extern u32 CDECL win32__except_handler3();
extern u32 CDECL win32__XcptFilter(u32, u32);
extern u32 CDECL win32_exit(u32);
extern u32 CDECL win32__exit(u32);
extern u32 CDECL win32__cexit();
extern u32 CDECL win32__c_exit();
extern u32 CDECL win32_srand(u32);
extern u32 CDECL win32_rand();
extern u32 WINAPI win32_InitCommonControlsEx(u32);
extern u32 WINAPI win32_PlaySoundW(u32, u32, u32);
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
    { "kernel32.dll", "FindResourceW", (winapi_proc)win32_FindResourceW },
    { "kernel32.dll", "LoadResource", (winapi_proc)win32_LoadResource },
    { "kernel32.dll", "LockResource", (winapi_proc)win32_LockResource },
    { "kernel32.dll", "lstrlenW", (winapi_proc)win32_lstrlenW },
    { "kernel32.dll", "lstrcpyW", (winapi_proc)win32_lstrcpyW },
    { "kernel32.dll", "GetModuleFileNameA", (winapi_proc)win32_GetModuleFileNameA },
    { "kernel32.dll", "GetStartupInfoA", (winapi_proc)win32_GetStartupInfoA },
    { "kernel32.dll", "GetPrivateProfileIntW", (winapi_proc)win32_GetPrivateProfileIntW },
    { "kernel32.dll", "GetPrivateProfileStringW", (winapi_proc)win32_GetPrivateProfileStringW },
    { "kernel32.dll", "OutputDebugStringA", (winapi_proc)win32_OutputDebugStringA },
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
    { "user32.dll", "RegisterClassW", (winapi_proc)win32_RegisterClassW },
    { "user32.dll", "CreateWindowExW", (winapi_proc)win32_CreateWindowExW },
    { "user32.dll", "DefWindowProcW", (winapi_proc)win32_DefWindowProcW },
    { "user32.dll", "MessageBoxW", (winapi_proc)win32_MessageBoxW },
    { "user32.dll", "LoadIconW", (winapi_proc)win32_LoadIconW },
    { "user32.dll", "LoadCursorW", (winapi_proc)win32_LoadCursorW },
    { "user32.dll", "LoadMenuW", (winapi_proc)win32_LoadMenuW },
    { "user32.dll", "LoadAcceleratorsW", (winapi_proc)win32_LoadAcceleratorsW },
    { "user32.dll", "LoadStringW", (winapi_proc)win32_LoadStringW },
    { "user32.dll", "GetMessageW", (winapi_proc)win32_GetMessageW },
    { "user32.dll", "PeekMessageW", (winapi_proc)win32_PeekMessageW },
    { "user32.dll", "DispatchMessageW", (winapi_proc)win32_DispatchMessageW },
    { "user32.dll", "TranslateAcceleratorW", (winapi_proc)win32_TranslateAcceleratorW },
    { "user32.dll", "SetDlgItemTextW", (winapi_proc)win32_SetDlgItemTextW },
    { "user32.dll", "GetDlgItemTextW", (winapi_proc)win32_GetDlgItemTextW },
    { "user32.dll", "SetDlgItemInt", (winapi_proc)win32_SetDlgItemInt },
    { "user32.dll", "GetDlgItemInt", (winapi_proc)win32_GetDlgItemInt },
    { "user32.dll", "GetDlgItem", (winapi_proc)win32_GetDlgItem },
    { "user32.dll", "DialogBoxParamW", (winapi_proc)win32_DialogBoxParamW },
    { "user32.dll", "EndDialog", (winapi_proc)win32_EndDialog },
    { "user32.dll", "GetMenuItemRect", (winapi_proc)win32_GetMenuItemRect },
    { "user32.dll", "MapWindowPoints", (winapi_proc)win32_MapWindowPoints },
    { "user32.dll", "PtInRect", (winapi_proc)win32_PtInRect },
    { "user32.dll", "SetRect", (winapi_proc)win32_SetRect },
    { "user32.dll", "ShellAboutW", (winapi_proc)win32_ShellAboutW },
    { "user32.dll", "WinHelpW", (winapi_proc)win32_WinHelpW },
    { "user32.dll", "SetMenu", (winapi_proc)win32_SetMenu },
    { "user32.dll", "CheckMenuItem", (winapi_proc)win32_CheckMenuItem },
    { "user32.dll", "PostMessageW", (winapi_proc)win32_PostMessageW },
    { "user32.dll", "SendMessageW", (winapi_proc)win32_SendMessageW },
    { "user32.dll", "wsprintfW", (winapi_proc)win32_wsprintfW },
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
    { "gdi32.dll", "CreateCompatibleBitmap", (winapi_proc)win32_CreateCompatibleBitmap },
    { "gdi32.dll", "SetDIBitsToDevice", (winapi_proc)win32_SetDIBitsToDevice },
    { "gdi32.dll", "SetROP2", (winapi_proc)win32_SetROP2 },
    { "gdi32.dll", "GetDeviceCaps", (winapi_proc)win32_GetDeviceCaps },
    { "gdi32.dll", "GetLayout", (winapi_proc)win32_GetLayout },
    { "gdi32.dll", "SetLayout", (winapi_proc)win32_SetLayout },
    { "advapi32.dll", "RegOpenKeyExA", (winapi_proc)win32_RegOpenKeyExA },
    { "advapi32.dll", "RegQueryValueExA", (winapi_proc)win32_RegQueryValueExA },
    { "advapi32.dll", "RegQueryValueExW", (winapi_proc)win32_RegQueryValueExW },
    { "advapi32.dll", "RegSetValueExW", (winapi_proc)win32_RegSetValueExW },
    { "advapi32.dll", "RegCreateKeyExW", (winapi_proc)win32_RegCreateKeyExW },
    { "advapi32.dll", "RegCloseKey", (winapi_proc)win32_RegCloseKey },
    { "msvcrt.dll", "_controlfp", (winapi_proc)win32__controlfp },
    { "msvcrt.dll", "__set_app_type", (winapi_proc)win32___set_app_type },
    { "msvcrt.dll", "__p__fmode", (winapi_proc)win32___p__fmode },
    { "msvcrt.dll", "__p__commode", (winapi_proc)win32___p__commode },
    { "msvcrt.dll", "_adjust_fdiv", (winapi_proc)win32__adjust_fdiv },
    { "msvcrt.dll", "__setusermatherr", (winapi_proc)win32___setusermatherr },
    { "msvcrt.dll", "_initterm", (winapi_proc)win32__initterm },
    { "msvcrt.dll", "__getmainargs", (winapi_proc)win32___getmainargs },
    { "msvcrt.dll", "_acmdln", (winapi_proc)&win32_data__acmdln },
    { "msvcrt.dll", "_except_handler3", (winapi_proc)win32__except_handler3 },
    { "msvcrt.dll", "_XcptFilter", (winapi_proc)win32__XcptFilter },
    { "msvcrt.dll", "exit", (winapi_proc)win32_exit },
    { "msvcrt.dll", "_exit", (winapi_proc)win32__exit },
    { "msvcrt.dll", "_cexit", (winapi_proc)win32__cexit },
    { "msvcrt.dll", "_c_exit", (winapi_proc)win32__c_exit },
    { "msvcrt.dll", "srand", (winapi_proc)win32_srand },
    { "msvcrt.dll", "rand", (winapi_proc)win32_rand },
    { "comctl32.dll", "InitCommonControlsEx", (winapi_proc)win32_InitCommonControlsEx },
    { "winmm.dll", "PlaySoundW", (winapi_proc)win32_PlaySoundW },
    { 0, 0, 0 }
};
const int winapi_export_count = 182;
static const unsigned char winapi_nargs_tbl[] = { 1, 0, 1, 0, 1, 0, 1, 2, 3, 2, 2, 2, 2, 1, 2, 1, 0, 3, 3, 4, 7, 5, 5, 1, 2, 4, 1, 1, 2, 1, 0, 0, 0, 4, 3, 1, 1, 3, 2, 1, 1, 2, 3, 1, 4, 6, 1, 4, 1, 1, 12, 2, 1, 1, 4, 5, 1, 1, 1, 4, 4, 4, 3, 2, 2, 2, 3, 4, 2, 1, 1, 1, 2, 2, 1, 2, 2, 2, 1, 0, 1, 6, 1, 1, 0, 0, 1, 1, 2, 2, 3, 7, 1, 3, 5, 0, 2, 4, 1, 12, 4, 4, 2, 2, 2, 2, 4, 4, 5, 1, 3, 3, 4, 4, 4, 2, 5, 2, 4, 4, 3, 5, 4, 4, 2, 3, 4, 4, 130, 5, 5, 4, 3, 4, 3, 5, 2, 2, 2, 1, 3, 1, 1, 2, 9, 1, 1, 5, 4, 6, 4, 3, 12, 2, 2, 1, 2, 5, 6, 6, 6, 9, 1, 130, 129, 128, 128, 128, 129, 130, 133, 0, 128, 130, 129, 129, 128, 128, 129, 128, 1, 3 };
u32 winapi_nargs_export(int i) { return (i >= 0 && i < winapi_export_count) ? winapi_nargs_tbl[i] : 0; }
