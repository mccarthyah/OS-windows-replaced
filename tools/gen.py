#!/usr/bin/env python3
"""Generate Win32 API glue from tools/winapi_spec.py:

  kernel/winapi_exports.c   - kernel export table (dll, name, function pointer)
  apps/gen_thunks.S         - two-instruction import thunks (jmp *__imp_X)
  apps/gen_iat.c            - IAT slot definitions in section .idata
  apps/include/win32_proto.h- prototypes for applications
  tools/import_list.json    - name -> IAT order (used by elf2pe.py)
"""
import os, json, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from winapi_spec import APIS, CDECL, DATA

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# The PE import directory built by tools/elf2pe.py has one contiguous IAT run
# per DLL, so the API list *must* be grouped by DLL (entries of the same DLL
# adjacent, in their original relative order).  Appended APIs used to break
# that and every interleaved DLL then resolved its imports against the wrong
# INT array (calls landed on unrelated functions with shifted arguments).
def _grouped(apis):
    order, groups = [], {}
    for a in apis:
        if a[0] not in groups:
            groups[a[0]] = []
            order.append(a[0])
        groups[a[0]].append(a)
    return [a for d in order for a in groups[d]]

APIS = _grouped(APIS)

def gen_exports():
    out = ["/* AUTO-GENERATED from tools/winapi_spec.py - do not edit */",
           '#include "types.h"',
           '#define WINAPI __attribute__((stdcall))',
           '#define CDECL __attribute__((cdecl))',
           "typedef u32 (WINAPI *winapi_proc)(void);",
           "struct winapi_export { const char *dll; const char *name; winapi_proc fn; };"]
    for (dll, name, ret, sig, params) in APIS:
        if name in DATA:
            # A data import: the IAT slot must hold the address of the
            # variable itself, so the app can read the pointer stored there.
            out.append("extern char *win32_data_%s;" % name)
            continue
        args = ", ".join("u32" for _ in params)
        # cdecl APIs must really be cdecl, otherwise the compiler decorates
        # the name (@N suffix) and the call through winapi_exports mismatches.
        cc = "CDECL" if name in CDECL else "WINAPI"
        out.append("extern u32 %s win32_%s(%s);" % (cc, name, args))
    out.append("const struct winapi_export winapi_exports[] = {")
    for (dll, name, ret, sig, params) in APIS:
        if name in DATA:
            out.append('    { "%s.dll", "%s", (winapi_proc)&win32_data_%s },' % (dll, name, name))
            continue
        out.append('    { "%s.dll", "%s", (winapi_proc)win32_%s },' % (dll, name, name))
    out.append("    { 0, 0, 0 }")
    out.append("};")
    out.append("const int winapi_export_count = %d;" % len(APIS))
    def _n(a):
        if a[1] in DATA:
            return 0
        return len(a[4]) | (0x80 if a[1] in CDECL else 0)
    out.append("static const unsigned char winapi_nargs_tbl[] = { " + ", ".join(str(_n(a)) for a in APIS) + " };")
    out.append("u32 winapi_nargs_export(int i) { return (i >= 0 && i < winapi_export_count) ? winapi_nargs_tbl[i] : 0; }")
    open(os.path.join(ROOT, "kernel/winapi_exports.c"), "w").write("\n".join(out) + "\n")

def gen_thunks():
    out = ["/* AUTO-GENERATED from tools/winapi_spec.py - do not edit */",
           ".code32", ".section .text"]
    for (dll, name, ret, sig, params) in APIS:
        if name in DATA:
            continue
        out.append(".globl %s" % name)
        out.append(".type %s,@function" % name)
        out.append("%s:" % name)
        out.append("    jmp *__imp_%s" % name)
        out.append(".globl __thunk_%s" % name)
        out.append("__thunk_%s:" % name)
    out.append('.section .note.GNU-stack,"",@progbits')
    open(os.path.join(ROOT, "apps/gen_thunks.S"), "w").write("\n".join(out) + "\n")

def gen_iat():
    # Emit the IAT as assembly: GCC emits section variables in reverse
    # declaration order, and GNU ld places tentative (COMMON) definitions in
    # reverse order as well.  An explicit .idata section written in APIS order
    # is the only layout that matches the import directory built by elf2pe.py.
    # tools/elf2pe.py asserts that the two agree.
    out = ["/* AUTO-GENERATED from tools/winapi_spec.py - do not edit */",
           ".code32",
           ".section .idata,\"aw\",@progbits",
           ".balign 4"]
    for (dll, name, ret, sig, params) in APIS:
        out.append(".globl __imp_%s" % name)
        out.append(".type __imp_%s,@object" % name)
        out.append(".size __imp_%s,4" % name)
        out.append("__imp_%s:" % name)
        out.append("    .long 0")
    out.append('.section .note.GNU-stack,"",@progbits')
    open(os.path.join(ROOT, "apps/gen_iat.S"), "w").write("\n".join(out) + "\n")
    # keep the old C file in sync as documentation of the slot names
    c = ["/* AUTO-GENERATED from tools/winapi_spec.py - do not edit */",
         "/* The real IAT lives in apps/gen_iat.S (assembly, declaration order). */"]
    c += ["extern void *__imp_%s;" % name for (_, name, _, _, _) in APIS]
    open(os.path.join(ROOT, "apps/gen_iat.c"), "w").write("\n".join(c) + "\n")

def gen_proto():
    out = ["/* AUTO-GENERATED from tools/winapi_spec.py - do not edit */",
           "#ifndef WIN32_PROTO_H", "#define WIN32_PROTO_H",
           "#ifndef WINAPI", "#define WINAPI __attribute__((stdcall))", "#endif",
           "typedef unsigned int DWORD; typedef unsigned short WORD; typedef unsigned char BYTE;",
           "typedef unsigned int UINT; typedef int BOOL; typedef unsigned int WPARAM; typedef unsigned int LPARAM;",
           "typedef int LONG; typedef int INT; typedef signed int s32; typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8; typedef short s16;",
           "typedef unsigned int UINT_PTR; typedef void* HANDLE; typedef void* HWND; typedef void* HDC; typedef void* HBRUSH;",
           "typedef void* HPEN; typedef void* HGDIOBJ; typedef void* HINSTANCE; typedef void* HMODULE; typedef void* HGLOBAL;",
           "typedef void* HLOCAL; typedef void* LPVOID; typedef const char* LPCSTR; typedef char* LPSTR;",
           "typedef unsigned int COLORREF; typedef int LRESULT; typedef void* HDESK;",
           "typedef LRESULT (WINAPI *WNDPROC)(HWND, UINT, WPARAM, LPARAM);",
           "typedef struct { LONG x, y; } POINT;",
           "typedef struct { LONG left, top, right, bottom; } RECT;",
           "typedef struct { UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;",
           "#define TRUE 1", "#define FALSE 0", "#define NULL ((void*)0)",
           "#define WM_CHAR 0x0102", "#define WM_PAINT 0x000F", "#define WM_CLOSE 0x0010",
           "#define WM_DESTROY 0x0002", "#define WM_COMMAND 0x0111", "#define WM_KEYDOWN 0x0100",
           "#define WM_SIZE 0x0005", "#define WM_LBUTTONDOWN 0x0201", "#define WM_RBUTTONDOWN 0x0204",
           "#define WM_MOUSEMOVE 0x0200", "#define WS_OVERLAPPED 0", "#define WS_CAPTION 0x00C00000",
           "#define WS_BORDER 0x00800000", "#define WS_VISIBLE 0x10000000", "#define WS_CHILD 0x40000000",
           "#define ES_MULTILINE 4", "#define ES_AUTOVSCROLL 0x40", "#define ES_AUTOHSCROLL 0x80",
           "#define SW_SHOW 5", "#define PS_SOLID 0", "#define TRANSPARENT 1", "#define OPAQUE 2",
           "#define IDOK 1", "#define IDCANCEL 2", "#define DT_LEFT 0", "#define DT_CENTER 1", "#define DT_RIGHT 2"]
    for (dll, name, ret, sig, params) in APIS:
        if name in DATA:
            continue
        out.append("%s WINAPI %s%s;" % (ret, name, sig))
    out.append("#endif")
    open(os.path.join(ROOT, "apps/include/win32_proto.h"), "w").write("\n".join(out) + "\n")

def gen_json():
    data = []
    for i, (dll, name, ret, sig, params) in enumerate(APIS):
        data.append({"index": i, "dll": dll + ".dll", "name": name, "nargs": len(params)})
    open(os.path.join(ROOT, "tools/import_list.json"), "w").write(json.dumps(data, indent=1))

if __name__ == "__main__":
    gen_exports(); gen_thunks(); gen_iat(); gen_proto(); gen_json()
    print("generated glue for %d APIs" % len(APIS))
