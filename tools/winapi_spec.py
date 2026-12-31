#!/usr/bin/env python3
"""Master specification of the Win32-style API implemented by this OS.

Each entry: (dll, name, rettype, paramlist, [param types...])
The parameter list is used to generate:
  * kernel/winapi_gen.h      - prototypes (stdcall) + API dispatch switch
  * kernel/winapi_tramp.S    - int 0x30 trampolines placed at fixed addresses
  * apps/include/win32_imports.h - prototypes for applications
  * apps/imports.ld          - names/addresses of the import address table slots
  * tools/import_table.txt   - which (dll, name) maps to which IAT slot
"""

# Parameter types are plain placeholders; implementations use the C types
# given in the `sig` string only for documentation.
APIS = [
    # ---------------- KERNEL32 ----------------
    ("kernel32", "ExitProcess",       "void",    "(UINT uExitCode)", ["u32"]),
    ("kernel32", "GetTickCount",      "u32",     "(void)", []),
    ("kernel32", "Sleep",             "void",    "(DWORD dwMilliseconds)", ["u32"]),
    ("kernel32", "GetLastError",      "u32",     "(void)", []),
    ("kernel32", "SetLastError",      "void",    "(DWORD dwErrCode)", ["u32"]),
    ("kernel32", "GetCommandLineA",   "char*",   "(void)", []),
    ("kernel32", "lstrlenA",          "int",     "(const char *s)", ["u32"]),
    ("kernel32", "lstrcpyA",          "char*",   "(char *d, const char *s)", ["u32", "u32"]),
    ("kernel32", "lstrcpynA",         "char*",   "(char *d, const char *s, int n)", ["u32", "u32", "u32"]),
    ("kernel32", "lstrcatA",          "char*",   "(char *d, const char *s)", ["u32", "u32"]),
    ("kernel32", "lstrcmpA",          "int",     "(const char *a, const char *b)", ["u32", "u32"]),
    ("kernel32", "lstrcmpiA",         "int",     "(const char *a, const char *b)", ["u32", "u32"]),
    ("kernel32", "GlobalAlloc",       "void*",   "(UINT flags, DWORD size)", ["u32", "u32"]),
    ("kernel32", "GlobalFree",        "void*",   "(void *p)", ["u32"]),
    ("kernel32", "LocalAlloc",        "void*",   "(UINT flags, UINT size)", ["u32", "u32"]),
    ("kernel32", "LocalFree",         "void*",   "(void *p)", ["u32"]),
    ("kernel32", "GetProcessHeap",    "void*",   "(void)", []),
    ("kernel32", "HeapAlloc",         "void*",   "(void *h, DWORD flags, DWORD size)", ["u32", "u32", "u32"]),
    ("kernel32", "HeapFree",          "int",     "(void *h, DWORD flags, void *p)", ["u32", "u32", "u32"]),
    ("kernel32", "HeapReAlloc",       "void*",   "(void *h, DWORD flags, void *p, DWORD size)", ["u32", "u32", "u32", "u32"]),
    ("kernel32", "CreateFileA",       "void*",   "(const char *name, DWORD access, DWORD share, void *sec, DWORD disp, DWORD flags, void *templ)", ["u32", "u32", "u32", "u32", "u32", "u32", "u32"]),
    ("kernel32", "ReadFile",          "int",     "(void *h, void *buf, DWORD n, DWORD *read, void *ovl)", ["u32", "u32", "u32", "u32", "u32"]),
    ("kernel32", "WriteFile",         "int",     "(void *h, const void *buf, DWORD n, DWORD *written, void *ovl)", ["u32", "u32", "u32", "u32", "u32"]),
    ("kernel32", "CloseHandle",       "int",     "(void *h)", ["u32"]),
    ("kernel32", "GetFileSize",       "u32",     "(void *h, DWORD *hi)", ["u32", "u32"]),
    ("kernel32", "SetFilePointer",    "u32",     "(void *h, s32 dist, s32 *hi, DWORD method)", ["u32", "u32", "u32", "u32"]),
    ("kernel32", "GetModuleHandleA",  "void*",   "(const char *name)", ["u32"]),
    ("kernel32", "LoadLibraryA",      "void*",   "(const char *name)", ["u32"]),
    ("kernel32", "GetProcAddress",    "void*",   "(void *mod, const char *name)", ["u32", "u32"]),
    ("kernel32", "ExitThread",        "void",    "(DWORD code)", ["u32"]),
    ("kernel32", "GetCurrentThreadId","u32",     "(void)", []),
    ("kernel32", "GetCurrentProcessId","u32",    "(void)", []),
    ("kernel32", "GetCurrentProcess", "void*",   "(void)", []),
    ("kernel32", "VirtualAlloc",      "void*",   "(void *addr, DWORD size, DWORD type, DWORD prot)", ["u32", "u32", "u32", "u32"]),
    ("kernel32", "VirtualFree",       "int",     "(void *addr, DWORD size, DWORD type)", ["u32", "u32", "u32"]),
    ("kernel32", "DeleteFileA",       "int",     "(const char *name)", ["u32"]),
    ("kernel32", "GetSystemTimeAsFileTime", "void", "(void *ft)", ["u32"]),

    # ---------------- USER32 ----------------
    ("user32", "MessageBoxA",         "int",     "(void *hwnd, const char *text, const char *cap, UINT type)", ["u32", "u32", "u32", "u32"]),
    ("user32", "RegisterClassA",      "u16",     "(const void *wc)", ["u32"]),
    ("user32", "RegisterClassExA",    "u16",     "(const void *wc)", ["u32"]),
    ("user32", "CreateWindowExA",     "void*",   "(DWORD ex, const char *cls, const char *title, DWORD style, int x, int y, int w, int h, void *parent, void *menu, void *inst, void *param)", ["u32", "u32", "u32", "u32", "u32", "u32", "u32", "u32", "u32", "u32", "u32", "u32"]),
    ("user32", "ShowWindow",          "int",     "(void *hwnd, int cmd)", ["u32", "u32"]),
    ("user32", "UpdateWindow",        "int",     "(void *hwnd)", ["u32"]),
    ("user32", "DestroyWindow",       "int",     "(void *hwnd)", ["u32"]),
    ("user32", "GetMessageA",         "int",     "(void *msg, void *hwnd, UINT min, UINT max)", ["u32", "u32", "u32", "u32"]),
    ("user32", "PeekMessageA",        "int",     "(void *msg, void *hwnd, UINT min, UINT max, UINT remove)", ["u32", "u32", "u32", "u32", "u32"]),
    ("user32", "TranslateMessage",    "int",     "(const void *msg)", ["u32"]),
    ("user32", "DispatchMessageA",    "u32",     "(const void *msg)", ["u32"]),
    ("user32", "PostQuitMessage",     "void",    "(int code)", ["u32"]),
    ("user32", "PostMessageA",        "int",     "(void *hwnd, UINT msg, u32 w, u32 l)", ["u32", "u32", "u32", "u32"]),
    ("user32", "SendMessageA",        "u32",     "(void *hwnd, UINT msg, u32 w, u32 l)", ["u32", "u32", "u32", "u32"]),
    ("user32", "DefWindowProcA",      "u32",     "(void *hwnd, UINT msg, u32 w, u32 l)", ["u32", "u32", "u32", "u32"]),
    ("user32", "InvalidateRect",      "int",     "(void *hwnd, const void *rect, int erase)", ["u32", "u32", "u32"]),
    ("user32", "GetClientRect",       "int",     "(void *hwnd, void *rect)", ["u32", "u32"]),
    ("user32", "GetWindowRect",       "int",     "(void *hwnd, void *rect)", ["u32", "u32"]),
    ("user32", "SetWindowTextA",      "int",     "(void *hwnd, const char *text)", ["u32", "u32"]),
    ("user32", "GetWindowTextA",      "int",     "(void *hwnd, char *buf, int max)", ["u32", "u32", "u32"]),
    ("user32", "SetTimer",            "u32",     "(void *hwnd, u32 id, UINT ms, void *proc)", ["u32", "u32", "u32", "u32"]),
    ("user32", "KillTimer",           "int",     "(void *hwnd, u32 id)", ["u32", "u32"]),
    ("user32", "GetKeyState",         "s16",     "(int vk)", ["u32"]),
    ("user32", "GetAsyncKeyState",    "s16",     "(int vk)", ["u32"]),
    ("user32", "GetSystemMetrics",    "int",     "(int idx)", ["u32"]),
    ("user32", "BeginPaint",          "void*",   "(void *hwnd, void *ps)", ["u32", "u32"]),
    ("user32", "EndPaint",            "int",     "(void *hwnd, const void *ps)", ["u32", "u32"]),
    ("user32", "GetDC",               "void*",   "(void *hwnd)", ["u32"]),
    ("user32", "ReleaseDC",           "int",     "(void *hwnd, void *hdc)", ["u32", "u32"]),
    ("user32", "LoadCursorA",         "void*",   "(void *inst, const char *name)", ["u32", "u32"]),
    ("user32", "LoadIconA",           "void*",   "(void *inst, const char *name)", ["u32", "u32"]),
    ("user32", "SetFocus",            "void*",   "(void *hwnd)", ["u32"]),
    ("user32", "GetFocus",            "void*",   "(void)", []),
    ("user32", "IsWindowVisible",     "int",     "(void *hwnd)", ["u32"]),
    ("user32", "MoveWindow",          "int",     "(void *hwnd, int x, int y, int w, int h, int repaint)", ["u32", "u32", "u32", "u32", "u32", "u32"]),
    ("user32", "SetForegroundWindow", "int",     "(void *hwnd)", ["u32"]),
    ("user32", "SetCapture",          "void*",   "(void *hwnd)", ["u32"]),
    ("user32", "ReleaseCapture",      "int",     "(void)", []),
    ("user32", "GetCapture",          "void*",   "(void)", []),
    ("user32", "SetCursor",           "void*",   "(void *cur)", ["u32"]),
    ("user32", "GetCursorPos",        "int",     "(void *pt)", ["u32"]),
    ("user32", "SetCursorPos",        "int",     "(int x, int y)", ["u32", "u32"]),
    ("user32", "GetWindowLongA",      "u32",     "(void *hwnd, int idx)", ["u32", "u32"]),
    ("user32", "SetWindowLongA",      "u32",     "(void *hwnd, int idx, u32 val)", ["u32", "u32", "u32"]),
    ("user32", "SetWindowPos",        "int",     "(void *hwnd, void *after, int x, int y, int cx, int cy, UINT flags)", ["u32", "u32", "u32", "u32", "u32", "u32", "u32"]),
    ("user32", "IsWindow",            "int",     "(void *hwnd)", ["u32"]),
    ("user32", "FillRect",            "int",     "(void *hdc, const void *rect, void *brush)", ["u32", "u32", "u32"]),
    ("user32", "DrawTextA",           "int",     "(void *hdc, const char *text, int len, void *rect, UINT fmt)", ["u32", "u32", "u32", "u32", "u32"]),
    ("user32", "GetDesktopWindow",    "void*",   "(void)", []),
    ("user32", "EnableWindow",        "int",     "(void *hwnd, int enable)", ["u32", "u32"]),
    ("user32", "SetLayeredWindowAttributes", "int", "(void *hwnd, u32 key, u8 alpha, u32 flags)", ["u32", "u32", "u32", "u32"]),

    # ---------------- GDI32 ----------------
    ("gdi32", "Rectangle",            "int",     "(void *hdc, int l, int t, int r, int b)", ["u32", "u32", "u32", "u32", "u32"]),
    ("gdi32", "Ellipse",              "int",     "(void *hdc, int l, int t, int r, int b)", ["u32", "u32", "u32", "u32", "u32"]),
    ("gdi32", "MoveToEx",             "int",     "(void *hdc, int x, int y, void *old)", ["u32", "u32", "u32", "u32"]),
    ("gdi32", "LineTo",               "int",     "(void *hdc, int x, int y)", ["u32", "u32", "u32"]),
    ("gdi32", "SetPixel",             "u32",     "(void *hdc, int x, int y, u32 color)", ["u32", "u32", "u32", "u32"]),
    ("gdi32", "GetPixel",             "u32",     "(void *hdc, int x, int y)", ["u32", "u32", "u32"]),
    ("gdi32", "TextOutA",             "int",     "(void *hdc, int x, int y, const char *s, int len)", ["u32", "u32", "u32", "u32", "u32"]),
    ("gdi32", "SetTextColor",         "u32",     "(void *hdc, u32 color)", ["u32", "u32"]),
    ("gdi32", "SetBkColor",           "u32",     "(void *hdc, u32 color)", ["u32", "u32"]),
    ("gdi32", "SetBkMode",            "int",     "(void *hdc, int mode)", ["u32", "u32"]),
    ("gdi32", "CreateSolidBrush",     "void*",   "(u32 color)", ["u32"]),
    ("gdi32", "CreatePen",            "void*",   "(int style, int width, u32 color)", ["u32", "u32", "u32"]),
    ("gdi32", "DeleteObject",         "int",     "(void *obj)", ["u32"]),
    ("gdi32", "GetStockObject",       "void*",   "(int idx)", ["u32"]),
    ("gdi32", "SelectObject",         "void*",   "(void *hdc, void *obj)", ["u32", "u32"]),
    ("gdi32", "BitBlt",               "int",     "(void *dst, int x, int y, int w, int h, void *src, int sx, int sy, u32 rop)", ["u32", "u32", "u32", "u32", "u32", "u32", "u32", "u32", "u32"]),
    ("gdi32", "CreateCompatibleDC",   "void*",   "(void *hdc)", ["u32"]),
    ("gdi32", "DeleteDC",             "int",     "(void *hdc)", ["u32"]),
    ("gdi32", "CreateBitmap",         "void*",   "(int w, int h, UINT planes, UINT bpp, const void *bits)", ["u32", "u32", "u32", "u32", "u32"]),
    ("gdi32", "GetTextExtentPoint32A","int",     "(void *hdc, const char *s, int len, void *size)", ["u32", "u32", "u32", "u32"]),
    ("gdi32", "PatBlt",               "int",     "(void *hdc, int x, int y, int w, int h, u32 rop)", ["u32", "u32", "u32", "u32", "u32", "u32"]),
    ("gdi32", "SetViewportOrgEx",     "int",     "(void *hdc, int x, int y, void *old)", ["u32", "u32", "u32", "u32"]),
]

def snake(name):
    return name.lower()

def gen_kernel_header(apis, iat_base):
    out = []
    out.append("/* AUTO-GENERATED by tools/gen.py from tools/winapi_spec.py - do not edit */")
    out.append("#ifndef WINAPI_GEN_H")
    out.append("#define WINAPI_GEN_H")
    out.append("#include \"types.h\"")
    out.append("#define WINAPI __attribute__((stdcall))")
    out.append("#define WINAPI_NUM %d" % len(apis))
    out.append("/* IAT slots relocatable inside applications (RVA %#x) */" % (iat_base - 0x00800000))
    names = []
    for i, (dll, name, ret, sig, params) in enumerate(apis):
        out.append("extern u32 winapi_%d(const u32 *a);" % i)
        names.append(name)
    out.append("typedef u32 (*winapi_fn)(const u32 *);")
    out.append("extern winapi_fn winapi_table[WINAPI_NUM];")
    out.append("extern const char *winapi_names[WINAPI_NUM];")
    out.append("extern const char *winapi_dlls[WINAPI_NUM];")
    out.append("extern const u8 winapi_nargs[WINAPI_NUM];")
    out.append("#endif")
    return "\n".join(out) + "\n"

def gen_names_c(apis):
    out = ["/* AUTO-GENERATED by tools/gen.py */", "#include \"types.h\"", "#include \"winapi_gen.h\""]
    out.append("const char *winapi_names[WINAPI_NUM] = {")
    for (dll, name, ret, sig, params) in apis:
        out.append('    "%s",' % name)
    out.append("};")
    out.append("const char *winapi_dlls[WINAPI_NUM] = {")
    for (dll, name, ret, sig, params) in apis:
        out.append('    "%s.dll",' % dll)
    out.append("};")
    out.append("const u8 winapi_nargs[WINAPI_NUM] = {")
    for (dll, name, ret, sig, params) in apis:
        out.append("    %d," % len(params))
    out.append("};")
    return "\n".join(out) + "\n"

def gen_tramp_asm(apis, tramp_base):
    """Emit a blob of stdcall trampolines, one per API, at fixed addresses.
    Each trampoline:  mov $i, %eax ; int $0x30 ; ret $nargs*4
    We place each at a fixed 16-byte slot so addresses are deterministic."""
    out = ["/* AUTO-GENERATED by tools/gen.py */", ".code32", ".section .text", ".globl winapi_trampolines", "winapi_trampolines:"]
    for i, (dll, name, ret, sig, params) in enumerate(apis):
        out.append("    .balign 16")
        out.append("winapi_tramp_%d:" % i)
        out.append("    movl $%d, %%eax" % i)
        out.append("    int $0x30")
        if params:
            out.append("    ret $%d" % (len(params) * 4))
        else:
            out.append("    ret")
        out.append("    .fill %d, 1, 0x90" % (16 - 5 - 2 - (3 if params else 1)))
    out.append(".globl winapi_trampoline_size")
    out.append("winapi_trampoline_size: .long . - winapi_trampolines")
    return "\n".join(out) + "\n"

def gen_dispatch_c(apis):
    """Generates win32_syscall(regs) + dispatch to typed implementations."""
    out = ["/* AUTO-GENERATED by tools/gen.py - syscall dispatcher for int 0x30 */",
           "#include \"types.h\"", "#include \"winapi_gen.h\"",
           "struct regs_ { u32 gs, fs, es, ds; u32 edi, esi, ebp, esp, ebx, edx, ecx, eax; u32 int_no, err_code; u32 eip, cs, eflags, useresp, ss; };",
           "u32 winapi_ret;",
           "void win32_syscall(struct regs_ *r);",
           "void win32_syscall(struct regs_ *r) {",
           "    u32 num = r->eax;",
           "    const u32 *a = (const u32 *)r->esp + 1;",
           "    if (num >= WINAPI_NUM) { r->eax = 0; return; }",
           "    r->eax = winapi_table[num](a);",
           "}",
           "winapi_fn winapi_table[WINAPI_NUM] = {"]
    for i, (dll, name, ret, sig, params) in enumerate(apis):
        out.append("    winapi_%d," % i)
    out.append("};")
    return "\n".join(out) + "\n"

def gen_dispatch_wrappers(apis):
    """u32 winapi_N(const u32 *a) wrappers that call the typed implementation."""
    out = ["/* AUTO-GENERATED wrappers: convert syscall arg array to typed call */",
           "#include \"types.h\"", "#include \"winapi_gen.h\"",
           "extern u32 impl_ret(void);"]
    for i, (dll, name, ret, sig, params) in enumerate(apis):
        fp = ", ".join("a[%d]" % k for k in range(len(params)))
        if ret == "void":
            out.append("extern void impl_%d(%s);" % (i, ", ".join("u32" for _ in params)))
            out.append("u32 winapi_%d(const u32 *a) { impl_%d(%s); return 0; }" % (i, i, fp))
        else:
            out.append("extern u32 impl_%d(%s);" % (i, ", ".join("u32" for _ in params)))
            out.append("u32 winapi_%d(const u32 *a) { return impl_%d(%s); }" % (i, i, fp))
    return "\n".join(out) + "\n"

def gen_app_header(apis):
    out = ["/* AUTO-GENERATED by tools/gen.py from tools/winapi_spec.py */",
           "#ifndef WIN32_IMPORTS_H", "#define WIN32_IMPORTS_H",
           "#define WINAPI __attribute__((stdcall))",
           "typedef unsigned int DWORD; typedef unsigned short WORD; typedef unsigned char BYTE;",
           "typedef unsigned int UINT; typedef int BOOL; typedef unsigned int WPARAM; typedef unsigned int LPARAM;",
           "typedef int LONG; typedef int INT; typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;",
           "typedef unsigned int UINT_PTR; typedef void* HANDLE; typedef void* HWND; typedef void* HDC; typedef void* HBRUSH;",
           "typedef void* HPEN; typedef void* HGDIOBJ; typedef void* HINSTANCE; typedef void* HMODULE; typedef void* HGLOBAL;",
           "typedef void* HLOCAL; typedef void* LPVOID; typedef const char* LPCSTR; typedef char* LPSTR; typedef void* WNDPROC;",
           "typedef unsigned int COLORREF; typedef long LRESULT; typedef unsigned int WNDPROC;",
           "typedef struct { LONG x, y; } POINT;",
           "typedef struct { LONG left, top, right, bottom; } RECT;",
           "#define TRUE 1", "#define FALSE 0", "#define NULL ((void*)0)"]
    for (dll, name, ret, sig, params) in apis:
        out.append("%s WINAPI %s %s;" % (ret, name, sig))
    out.append("#endif")
    return "\n".join(out) + "\n"

def gen_imports_ld(apis, iat_base):
    out = ["/* AUTO-GENERATED by tools/gen.py - import address table slots */"]
    for i, (dll, name, ret, sig, params) in enumerate(apis):
        out.append("__imp_%s = %#x;" % (name, iat_base + 4 * i))
    out.append("__iat_base = %#x;" % iat_base)
    return "\n".join(out) + "\n"

def gen_import_table(apis, iat_base, path, iat_rva):
    lines = []
    for i, (dll, name, ret, sig, params) in enumerate(apis):
        lines.append("%s %s %#x" % (dll, name, iat_rva + 4 * i))
    open(path, "w").write("\n".join(lines) + "\n")
    return len(lines)

if __name__ == "__main__":
    print(len(APIS), "APIs")
    for i, a in enumerate(APIS):
        print(i, a[0], a[1])
