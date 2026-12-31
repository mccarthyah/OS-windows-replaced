#ifndef PE_H
#define PE_H
#include "types.h"

/* PE loader + 32-bit x86 interpreter for running Win32-style PE32 apps */
int pe_load(const char *path, u8 **image_out, u32 *size_out);
int pe_run_file(const char *name);
void pe_app_exit(u32 code);
int pe_call_proc(u32 proc, u32 hwnd, u32 msg, u32 wp, u32 lp, u32 *out);

/* interpreter context (also used by the API layer) */
struct vmctx {
    u32 reg[8];   /* eax ecx edx ebx esp ebp esi edi */
    u32 eip;
    u32 flags;
    u32 running;
    int exit_code;
    u32 api_base;   /* virtual address where the API trampolines live */
    int blocked;
    u32 wake_tick;
};
extern struct vmctx *vm_current;
#endif
