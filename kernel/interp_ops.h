/* x86-32 instruction interpreter body (included by interp.c).
 * App image lives at app_img (real pointer), mapped from virtual app_base.
 * Addresses in [app_base, app_base+app_size) are translated; everything
 * else (heap pointers returned by Kernel32 APIs, the stack) is accessed
 * directly. */
enum { R_EAX, R_ECX, R_EDX, R_EBX, R_ESP, R_EBP, R_ESI, R_EDI };

#define APP_BASE 0x02000000u
static u8 *g_app_img = 0;
static u32 g_app_size = 0;
static u32 g_app_base = APP_BASE;   /* where the current image runs */

/* Thread Environment Block of the running app.  The CRT reads fs:[0] (SEH
 * chain) and fs:[0x18] (self pointer) during startup; the kernel is flat, so
 * fs-relative accesses are redirected to this scratch page instead. */
static u32 g_fs_base = 0;
static inline u32 teb_addr(u32 off) { return g_fs_base ? g_fs_base + off : off; }

static inline u32 xlat(u32 va)
{
    /* Only translate when the image did not land at its preferred base.
     * When g_app_img == (u8*)g_app_base the translation is the identity. */
    if (va >= g_app_base && va < g_app_base + g_app_size)
        return (u32)(g_app_img + (va - g_app_base));
    return va;
}
static inline u8  m8(u32 a)  { return *(u8*)xlat(a); }
static inline u16 m16(u32 a) { return *(u16*)xlat(a); }
static inline u32 m32(u32 a) { return *(u32*)xlat(a); }
static inline void w8(u32 a, u8 v)   { *(u8*)xlat(a) = v; }
static inline void w16(u32 a, u16 v) { *(u16*)xlat(a) = v; }
static inline void w32(u32 a, u32 v) { *(u32*)xlat(a) = v; }
static inline void wm(u32 a, u32 v, int sz)
{
    if (sz == 1) w8(a, (u8)v);
    else if (sz == 2) w16(a, (u16)v);
    else w32(a, v);
}
static inline u32 rm(u32 a, int sz)
{
    if (sz == 1) return m8(a);
    if (sz == 2) return m16(a);
    return m32(a);
}

/* operand size state */
static int opsz = 4;        /* 2 if 0x66 prefix */
static int seg_over = 0;    /* 0=none, 1=FS, 2=GS, 3=other */

static u32 getr(int r)
{
    if (opsz == 2) return g_vm.reg[r] & 0xFFFF;
    return g_vm.reg[r];
}
static void setr(int r, u32 v)
{
    if (opsz == 2) g_vm.reg[r] = (g_vm.reg[r] & 0xFFFF0000) | (v & 0xFFFF);
    else g_vm.reg[r] = v;
}
static u32 getr8(int r)
{
    if (r < 4) return g_vm.reg[r] & 0xFF;
    return (g_vm.reg[r - 4] >> 8) & 0xFF;
}
static void setr8(int r, u32 v)
{
    if (r < 4) g_vm.reg[r] = (g_vm.reg[r] & 0xFFFFFF00) | (v & 0xFF);
    else g_vm.reg[r - 4] = (g_vm.reg[r - 4] & 0xFFFF00FF) | ((v & 0xFF) << 8);
}

/* decode ModRM/SIB; returns address; is_reg set if it's a register operand */
static int modrm_addr(u32 *addr, int *reg_out, int *is_mem)
{
    u8 modrm = m8(g_vm.eip++);
    int mod = modrm >> 6, reg = (modrm >> 3) & 7, rm = modrm & 7;
    *reg_out = reg;
    if (mod == 3) { *is_mem = 0; *addr = rm; return rm; }
    *is_mem = 1;
    u32 a = 0;
    if (rm == 4) {
        u8 sib = m8(g_vm.eip++);
        int scale = sib >> 6, idx = (sib >> 3) & 7, base = sib & 7;
        if (base == 5 && mod == 0) { a = m32(g_vm.eip); g_vm.eip += 4; }
        else a = g_vm.reg[base];
        if (idx != 4) a += g_vm.reg[idx] << scale;
    } else if (rm == 5 && mod == 0) {
        a = m32(g_vm.eip); g_vm.eip += 4;
    } else {
        a = g_vm.reg[rm];
    }
    if (mod == 1) a += (s32)(s8)m8(g_vm.eip++);
    else if (mod == 2) { a += m32(g_vm.eip); g_vm.eip += 4; }
    if (seg_over == 1) a = teb_addr(a);            /* fs:[off] -> TEB page */
    *addr = a;
    return rm;
}

static u32 read_rm(u32 addr, int is_mem, int sz)
{
    if (!is_mem) {
        if (sz == 1) return getr8(addr);
        return getr(addr);
    }
    return rm(addr, sz);
}
static void write_rm(u32 addr, int is_mem, int sz, u32 v)
{
    if (!is_mem) {
        if (sz == 1) setr8(addr, v);
        else setr(addr, v);
        return;
    }
    wm(addr, v, sz);
}

static void push32(u32 v) { g_vm.reg[R_ESP] -= 4; w32(g_vm.reg[R_ESP], v); }
static u32 pop32(void) { u32 v = m32(g_vm.reg[R_ESP]); g_vm.reg[R_ESP] += 4; return v; }
static void push16(u32 v) { g_vm.reg[R_ESP] -= 2; w16(g_vm.reg[R_ESP], (u16)v); }
static u32 pop16(void) { u32 v = m16(g_vm.reg[R_ESP]); g_vm.reg[R_ESP] += 2; return v; }

/* condition codes */
static int cond(int cc)
{
    /* x86 condition codes: bit 0 inverts the base condition (e.g. 4=JE, 5=JNE;
     * 2=JB, 3=JAE; C=JL, D=JGE). */
    int cf = (g_vm.flags & FL_CF) != 0, zf = (g_vm.flags & FL_ZF) != 0, sf = (g_vm.flags & FL_SF) != 0, of = (g_vm.flags & FL_OF) != 0;
    int r;
    switch (cc & 0xE) {
    case 0x0: r = of; break;               /* O / NO */
    case 0x2: r = cf; break;               /* B / AE */
    case 0x4: r = zf; break;               /* E / NE */
    case 0x6: r = cf || zf; break;         /* BE / A */
    case 0x8: r = sf; break;               /* S / NS */
    case 0xA: r = (sf != of); break;       /* P / NP (parity rarely used) */
    case 0xC: r = (sf != of); break;       /* L / GE */
    default:  r = zf || (sf != of); break; /* LE / G */
    }
    return (cc & 1) ? !r : r;
}

/* immediates respecting operand size */
static u32 imm(int sz)
{
    if (sz == 1) { u32 v = (s8)m8(g_vm.eip); g_vm.eip += 1; return v & 0xFF; }
    if (opsz == 2) { u32 v = m16(g_vm.eip); g_vm.eip += 2; return v; }
    u32 v = m32(g_vm.eip); g_vm.eip += 4; return v;
}
static u32 imms8(int sz)
{
    if (sz == 1) { u32 v = (s8)m8(g_vm.eip); g_vm.eip += 1; return v & 0xFF; }
    u32 v = (u32)(s32)(s8)m8(g_vm.eip); g_vm.eip += 1;
    if (opsz == 2) v &= 0xFFFF;
    return v;
}
static u32 immv(int sz) { return sz == 1 ? (imm(1) & 0xFF) : imm(sz); }

static int parity(u32 v) { v &= 0xFF; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return !(v & 1); }

/* ALU operation: op 0=add 1=or 2=adc 3=sbb 4=and 5=sub 6=xor 7=cmp */
static u32 alu(int op, u32 a, u32 b, int sz)
{
    u32 mask = sz == 1 ? 0xFF : (sz == 2 ? 0xFFFF : 0xFFFFFFFF);
    u32 sign = sz == 1 ? 0x80 : (sz == 2 ? 0x8000 : 0x80000000);
    u32 r;
    switch (op) {
    case 0: r = a + b; g_vm.flags &= ~(FL_CF|FL_OF); if ((r & ~mask) != 0) g_vm.flags |= FL_CF; if (((a ^ r) & (b ^ r)) & sign) g_vm.flags |= FL_OF; break;
    case 1: r = a | b; g_vm.flags &= ~(FL_CF|FL_OF); break;
    case 2: { u32 c = (g_vm.flags & FL_CF) ? 1 : 0; u64 t = (u64)(a & mask) + (b & mask) + c; r = (u32)t; g_vm.flags &= ~(FL_CF|FL_OF); if (t > mask) g_vm.flags |= FL_CF; if (((a ^ r) & (b ^ r)) & sign) g_vm.flags |= FL_OF; break; }
    case 3: { u32 c = (g_vm.flags & FL_CF) ? 1 : 0; u32 t = (a & mask) - (b & mask) - c; r = (u32)t; g_vm.flags &= ~(FL_CF|FL_OF); if ((a & mask) < (b & mask) + c) g_vm.flags |= FL_CF; if (((a ^ b) & (a ^ r)) & sign) g_vm.flags |= FL_OF; break; }
    case 4: r = a & b; g_vm.flags &= ~(FL_CF|FL_OF); break;
    case 5: case 7: r = a - b; g_vm.flags &= ~(FL_CF|FL_OF); if ((a & mask) < (b & mask)) g_vm.flags |= FL_CF; if (((a ^ b) & (a ^ r)) & sign) g_vm.flags |= FL_OF; break;
    default: r = a ^ b; g_vm.flags &= ~(FL_CF|FL_OF); break;
    }
    r &= mask;
    g_vm.flags &= ~(FL_ZF|FL_SF);
    if (r == 0) g_vm.flags |= FL_ZF;
    if (r & sign) g_vm.flags |= FL_SF;
    if (parity(r)) g_vm.flags |= 0x4;
    return r;
}

static u32 shift_op(int op, u32 v, u32 c, int sz)
{
    u32 mask = sz == 1 ? 0xFF : (sz == 2 ? 0xFFFF : 0xFFFFFFFF);
    int bits = sz == 1 ? 8 : (sz == 2 ? 16 : 32);
    v &= mask;
    if (op == 0 || op == 1 || op == 4 || op == 5) c &= bits == 32 ? 31 : 31;
    if (c == 0) return v;
    u32 r = v;
    switch (op) {
    case 0: /* rol */
        c %= bits; r = ((v << c) | (v >> (bits - c))) & mask;
        g_vm.flags &= ~(FL_CF|FL_OF);
        if (r & 1) g_vm.flags |= FL_CF;
        break;
    case 1: /* ror */
        c %= bits; r = ((v >> c) | (v << (bits - c))) & mask;
        g_vm.flags &= ~(FL_CF|FL_OF);
        if (r & (1u << (bits-1))) g_vm.flags |= FL_CF;
        break;
    case 2: /* rcl */
        { c %= (bits + 1); u32 cf = (g_vm.flags & FL_CF) ? 1 : 0;
          while (c--) { u32 ncf = (v >> (bits - 1)) & 1; v = ((v << 1) | cf) & mask; cf = ncf; }
          r = v; g_vm.flags &= ~(FL_CF|FL_OF); if (cf) g_vm.flags |= FL_CF; }
        break;
    case 3: /* rcr */
        { c %= (bits + 1); u32 cf = (g_vm.flags & FL_CF) ? 1 : 0;
          while (c--) { u32 ncf = v & 1; v = ((v >> 1) | (cf << (bits - 1))) & mask; cf = ncf; }
          r = v; g_vm.flags &= ~(FL_CF|FL_OF); if (cf) g_vm.flags |= FL_CF; }
        break;
    case 4: /* shl */
        g_vm.flags &= ~(FL_CF|FL_OF);
        if (c <= (u32)bits && ((v >> (bits - c)) & 1)) g_vm.flags |= FL_CF;
        r = (v << c) & mask;
        if (c == 1 && (((r >> (bits-1)) & 1) ^ ((g_vm.flags & FL_CF) ? 1 : 0))) g_vm.flags |= FL_OF;
        break;
    case 5: /* shr */
        g_vm.flags &= ~(FL_CF|FL_OF);
        if (c <= (u32)bits && ((v >> (c - 1)) & 1)) g_vm.flags |= FL_CF;
        r = (v >> c) & mask;
        if (c == 1 && (v & (1u << (bits-1)))) g_vm.flags |= FL_OF;
        break;
    default: /* sar */
        g_vm.flags &= ~(FL_CF|FL_OF);
        if (c <= (u32)bits && ((v >> (c - 1)) & 1)) g_vm.flags |= FL_CF;
        { s32 sv = (sz == 1) ? (s8)v : (sz == 2 ? (s16)v : (s32)v);
          r = (u32)(sv >> (c > 31 ? 31 : c)) & mask; }
        if (c == 1) g_vm.flags &= ~FL_OF;
        break;
    }
    g_vm.flags &= ~(FL_ZF|FL_SF);
    if (r == 0) g_vm.flags |= FL_ZF;
    if (r & (1u << (bits - 1))) g_vm.flags |= FL_SF;
    return r;
}

/* multiply helpers */
static u32 imul_rm(u32 a, u32 b, int sz) { return (u32)((s32)a * (s32)b); }

/* main single-instruction step */
static void step_instruction(struct vmctx *vm)
{
    (void)vm;
    opsz = 4;
    seg_over = 0;
    u8 op;
again:
    op = m8(g_vm.eip++);
    if (op == 0x66) { opsz = 2; goto again; }
    if (op == 0x64) { seg_over = 1; goto again; }   /* fs: */
    if (op == 0x65) { seg_over = 2; goto again; }   /* gs: */
    if (op == 0x2E || op == 0x36 || op == 0x3E || op == 0x26) { seg_over = 3; goto again; }
    if (op == 0xF0) { goto again; } /* lock prefix */

    int sz = opsz;
    u32 addr; int reg, is_mem;

    switch (op) {
    /* ---- basic ALU group ---- */
    case 0x00: case 0x08: case 0x10: case 0x18: case 0x20: case 0x28: case 0x30: case 0x38: {
        int aop = op >> 3;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, 1), b = getr8(reg);
        u32 r = alu(aop, v, b, 1);
        if (aop != 7) write_rm(addr, is_mem, 1, r);
        break;
    }
    case 0x01: case 0x09: case 0x11: case 0x19: case 0x21: case 0x29: case 0x31: case 0x39: {
        int aop = op >> 3;
        int sz2 = opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2), b = getr(reg);
        u32 r = alu(aop, v, b, sz2);
        if (aop != 7) write_rm(addr, is_mem, sz2, r);
        break;
    }
    case 0x02: case 0x0A: case 0x12: case 0x1A: case 0x22: case 0x2A: case 0x32: case 0x3A: {
        int aop = op >> 3;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, 1), a = getr8(reg);
        u32 r = alu(aop, a, v, 1);
        if (aop != 7) setr8(reg, r);
        break;
    }
    case 0x03: case 0x0B: case 0x13: case 0x1B: case 0x23: case 0x2B: case 0x33: case 0x3B: {
        int aop = op >> 3;
        int sz2 = opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2), a = getr(reg);
        u32 r = alu(aop, a, v, sz2);
        if (aop != 7) setr(reg, r);
        break;
    }
    case 0x04: case 0x0C: case 0x14: case 0x1C: case 0x24: case 0x2C: case 0x34: case 0x3C: {
        int aop = op >> 3;
        u32 r = alu(aop, getr8(0), imm(1), 1);
        if (aop != 7) setr8(0, r);
        break;
    }
    case 0x05: case 0x0D: case 0x15: case 0x1D: case 0x25: case 0x2D: case 0x35: case 0x3D: {
        int aop = op >> 3;
        u32 r = alu(aop, getr(0), immv(opsz), opsz);
        if (aop != 7) setr(0, r);
        break;
    }
    /* push/pop seg */
    case 0x06: push32(g_vm.reg[0]); push32(0x10); break;  /* push es (fake) */
    case 0x07: pop32(); break;
    case 0x0E: push32(0x08); break;
    case 0x16: push32(0x10); break;
    case 0x17: pop32(); break;
    case 0x1E: push32(0x10); break;
    case 0x1F: pop32(); break;
    /* decimal adjust: approximate as no-op (rare in gcc output) */
    case 0x27: case 0x2F: case 0x37: case 0x3F: break;
    /* inc/dec r32 */
    case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47: {
        int r = op - 0x40;
        u32 f = g_vm.flags;
        u32 v = alu(0, getr(r), 1, opsz);
        g_vm.flags = (g_vm.flags & ~FL_CF) | (f & FL_CF);
        setr(r, v);
        break;
    }
    case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F: {
        int r = op - 0x48;
        u32 f = g_vm.flags;
        u32 v = alu(5, getr(r), 1, opsz);
        g_vm.flags = (g_vm.flags & ~FL_CF) | (f & FL_CF);
        setr(r, v);
        break;
    }
    /* push/pop r32 */
    case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: {
        int r = op - 0x50;
        if (opsz == 2) push16(g_vm.reg[r]); else push32(g_vm.reg[r]);
        break;
    }
    case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F: {
        int r = op - 0x58;
        if (opsz == 2) setr(r, pop16()); else g_vm.reg[r] = pop32();
        break;
    }
    case 0x60: { /* pusha */
        u32 sp = g_vm.reg[R_ESP];
        push32(g_vm.reg[R_EAX]); push32(g_vm.reg[R_ECX]); push32(g_vm.reg[R_EDX]); push32(g_vm.reg[R_EBX]);
        push32(sp); push32(g_vm.reg[R_EBP]); push32(g_vm.reg[R_ESI]); push32(g_vm.reg[R_EDI]);
        break;
    }
    case 0x61: { /* popa */
        g_vm.reg[R_EDI] = pop32(); g_vm.reg[R_ESI] = pop32(); g_vm.reg[R_EBP] = pop32(); pop32();
        g_vm.reg[R_EBX] = pop32(); g_vm.reg[R_EDX] = pop32(); g_vm.reg[R_ECX] = pop32(); g_vm.reg[R_EAX] = pop32();
        break;
    }
    case 0x68: push32(immv(opsz)); break;                       /* push imm32 */
    case 0x6A: { u32 v = (u32)(s32)(s8)m8(g_vm.eip++); if (opsz == 2) push16(v); else push32(v); break; }  /* push imm8 */
    case 0x69: { /* imul r, r/m, imm */
        int sz2 = opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2), i = immv(sz2);
        setr(reg, (u32)((s32)v * (s32)i));
        break;
    }
    case 0x6B: { /* imul r, r/m, imm8 */
        int sz2 = opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2), i = (u32)(s32)(s8)m8(g_vm.eip++);
        setr(reg, (u32)((s32)v * (s32)i));
        break;
    }
    case 0x63: { /* movsxd (arpl in 32-bit; gcc uses 0x63 rarely) */
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, opsz);
        setr(reg, (u32)(s32)(s16)v);
        break;
    }
    /* string ops */
    case 0xA4: { /* movsb */
        u32 c = g_vm.reg[R_ECX];
        s32 d = (g_vm.flags & FL_DF) ? -1 : 1;
        while (c--) { w8(g_vm.reg[R_EDI], m8(g_vm.reg[R_ESI])); g_vm.reg[R_ESI] += d; g_vm.reg[R_EDI] += d; }
        g_vm.reg[R_ECX] = 0;
        break;
    }
    case 0xA5: { /* movsd */
        u32 c = g_vm.reg[R_ECX];
        s32 d = (g_vm.flags & FL_DF) ? -4 : 4;
        while (c--) { w32(g_vm.reg[R_EDI], m32(g_vm.reg[R_ESI])); g_vm.reg[R_ESI] += d; g_vm.reg[R_EDI] += d; }
        g_vm.reg[R_ECX] = 0;
        break;
    }
    case 0xA6: { /* cmpsb */
        u32 c = g_vm.reg[R_ECX]; s32 d = (g_vm.flags & FL_DF) ? -1 : 1;
        while (c--) { alu(7, m8(g_vm.reg[R_ESI]), m8(g_vm.reg[R_EDI]), 1); g_vm.reg[R_ESI] += d; g_vm.reg[R_EDI] += d; if (!(g_vm.flags & FL_ZF)) { g_vm.reg[R_ECX] = c; return; } }
        g_vm.reg[R_ECX] = 0; break;
    }
    case 0xA7: { /* cmpsd */
        u32 c = g_vm.reg[R_ECX]; s32 d = (g_vm.flags & FL_DF) ? -4 : 4;
        while (c--) { alu(7, m32(g_vm.reg[R_ESI]), m32(g_vm.reg[R_EDI]), 4); g_vm.reg[R_ESI] += d; g_vm.reg[R_EDI] += d; if (!(g_vm.flags & FL_ZF)) { g_vm.reg[R_ECX] = c; return; } }
        g_vm.reg[R_ECX] = 0; break;
    }
    case 0xAA: { /* stosb */
        u32 c = g_vm.reg[R_ECX]; s32 d = (g_vm.flags & FL_DF) ? -1 : 1;
        while (c--) { w8(g_vm.reg[R_EDI], (u8)g_vm.reg[R_EAX]); g_vm.reg[R_EDI] += d; }
        g_vm.reg[R_ECX] = 0; break;
    }
    case 0xAB: { /* stosd */
        u32 c = g_vm.reg[R_ECX]; s32 d = (g_vm.flags & FL_DF) ? -4 : 4;
        while (c--) { w32(g_vm.reg[R_EDI], g_vm.reg[R_EAX]); g_vm.reg[R_EDI] += d; }
        g_vm.reg[R_ECX] = 0; break;
    }
    case 0xAC: { /* lodsb */
        u32 c = g_vm.reg[R_ECX]; s32 d = (g_vm.flags & FL_DF) ? -1 : 1;
        while (c--) { setr8(0, m8(g_vm.reg[R_ESI])); g_vm.reg[R_ESI] += d; }
        g_vm.reg[R_ECX] = 0; break;
    }
    case 0xAD: { /* lodsd */
        u32 c = g_vm.reg[R_ECX]; s32 d = (g_vm.flags & FL_DF) ? -4 : 4;
        while (c--) { g_vm.reg[R_EAX] = m32(g_vm.reg[R_ESI]); g_vm.reg[R_ESI] += d; }
        g_vm.reg[R_ECX] = 0; break;
    }
    case 0xAE: { /* scasb */
        u32 c = g_vm.reg[R_ECX]; s32 d = (g_vm.flags & FL_DF) ? -1 : 1;
        while (c--) { alu(7, (u8)g_vm.reg[R_EAX], m8(g_vm.reg[R_EDI]), 1); g_vm.reg[R_EDI] += d; if (!(g_vm.flags & FL_ZF)) { g_vm.reg[R_ECX] = c; return; } }
        g_vm.reg[R_ECX] = 0; break;
    }
    case 0xAF: { /* scasd */
        u32 c = g_vm.reg[R_ECX]; s32 d = (g_vm.flags & FL_DF) ? -4 : 4;
        while (c--) { alu(7, g_vm.reg[R_EAX], m32(g_vm.reg[R_EDI]), 4); g_vm.reg[R_EDI] += d; if (!(g_vm.flags & FL_ZF)) { g_vm.reg[R_ECX] = c; return; } }
        g_vm.reg[R_ECX] = 0; break;
    }
    /* shifts with imm8 */
    case 0xC0: case 0xC1: {
        int sz2 = op == 0xC0 ? 1 : opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2);
        u32 c = m8(g_vm.eip++);
        u32 r = shift_op(reg, v, c, sz2);
        write_rm(addr, is_mem, sz2, r);
        break;
    }
    case 0xD0: case 0xD1: {
        int sz2 = op == 0xD0 ? 1 : opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2);
        u32 r = shift_op(reg, v, 1, sz2);
        write_rm(addr, is_mem, sz2, r);
        break;
    }
    case 0xD2: case 0xD3: {
        int sz2 = op == 0xD2 ? 1 : opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2);
        u32 c = g_vm.reg[R_ECX] & 0xFF;
        u32 r = shift_op(reg, v, c, sz2);
        write_rm(addr, is_mem, sz2, r);
        break;
    }
    case 0x80: case 0x82: { /* ALU r/m8, imm8 */
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, 1);
        u32 i = imm(1) & 0xFF;
        u32 r = alu(reg, v, i, 1);
        if (reg != 7) write_rm(addr, is_mem, 1, r);
        break;
    }
    case 0x81: { /* ALU r/m, imm32 */
        int sz2 = opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2);
        u32 i = immv(sz2);
        u32 r = alu(reg, v, i, sz2);
        if (reg != 7) write_rm(addr, is_mem, sz2, r);
        break;
    }
    case 0x83: { /* ALU r/m, imm8 (sign-extended) */
        int sz2 = opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2);
        u32 i = imms8(sz2);
        u32 r = alu(reg, v, i, sz2);
        if (reg != 7) write_rm(addr, is_mem, sz2, r);
        break;
    }
    case 0x84: { modrm_addr(&addr, &reg, &is_mem); u32 a = read_rm(addr, is_mem, 1), b = getr8(reg); alu(4, a, b, 1); break; }
    case 0x85: { int sz2 = opsz; modrm_addr(&addr, &reg, &is_mem); u32 a = read_rm(addr, is_mem, sz2), b = getr(reg); alu(4, a, b, sz2); break; }
    case 0x86: { int sz2 = opsz; modrm_addr(&addr, &reg, &is_mem); u32 a = read_rm(addr, is_mem, sz2), b = getr(reg); write_rm(addr, is_mem, sz2, b); setr(reg, a); break; }
    case 0x87: { int sz2 = opsz; modrm_addr(&addr, &reg, &is_mem); u32 a = read_rm(addr, is_mem, sz2), b = getr(reg); write_rm(addr, is_mem, sz2, b); setr(reg, a); break; }
    case 0x88: { modrm_addr(&addr, &reg, &is_mem); write_rm(addr, is_mem, 1, getr8(reg)); break; }
    case 0x89: { int sz2 = opsz; modrm_addr(&addr, &reg, &is_mem); write_rm(addr, is_mem, sz2, getr(reg)); break; }
    case 0x8A: { modrm_addr(&addr, &reg, &is_mem); setr8(reg, read_rm(addr, is_mem, 1)); break; }
    case 0x8B: { int sz2 = opsz; modrm_addr(&addr, &reg, &is_mem); setr(reg, read_rm(addr, is_mem, sz2)); break; }
    case 0x8D: { int sz2 = opsz; modrm_addr(&addr, &reg, &is_mem); setr(reg, addr); break; }  /* lea */
    case 0x8F: { int sz2 = opsz; modrm_addr(&addr, &reg, &is_mem); u32 v = sz2 == 2 ? pop16() : pop32(); write_rm(addr, is_mem, sz2, v); break; }  /* pop r/m */
    case 0x90: break;  /* nop */
    case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: {
        int r = op - 0x90;
        u32 t = g_vm.reg[0]; g_vm.reg[0] = g_vm.reg[r]; g_vm.reg[r] = t;
        break;
    }
    case 0x98: /* cwde / cbw */
        if (opsz == 2) g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFF0000) | (u16)(s8)g_vm.reg[R_EAX];
        else g_vm.reg[R_EAX] = (u32)(s32)(s16)g_vm.reg[R_EAX];
        break;
    case 0x99: /* cdq / cwd */
        if (opsz == 2) g_vm.reg[R_EDX] = (g_vm.reg[R_EAX] & 0x8000) ? 0xFFFF : 0;
        else g_vm.reg[R_EDX] = (g_vm.reg[R_EAX] & 0x80000000) ? 0xFFFFFFFF : 0;
        break;
    case 0x9C: push32(g_vm.flags | 0x202); break;    /* pushfd */
    case 0x9D: g_vm.flags = pop32(); break;          /* popfd */
    case 0x9E: { /* sahf */
        u32 ah = (g_vm.reg[R_EAX] >> 8) & 0xFF;
        g_vm.flags = (g_vm.flags & ~0xD5) | (ah & 0xD5);
        break;
    }
    case 0x9F: { /* lahf */
        g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFF00FF) | ((g_vm.flags & 0xD5) << 8) | 0x0200;
        break;
    }
    case 0xA0: { u32 a = m32(g_vm.eip); g_vm.eip += 4; setr8(0, m8(a)); break; }
    case 0xA1: { u32 a = m32(g_vm.eip); g_vm.eip += 4; if (opsz == 2) setr(0, m16(a)); else g_vm.reg[R_EAX] = m32(a); break; }
    case 0xA2: { u32 a = m32(g_vm.eip); g_vm.eip += 4; w8(a, (u8)g_vm.reg[R_EAX]); break; }
    case 0xA3: { u32 a = m32(g_vm.eip); g_vm.eip += 4; if (opsz == 2) w16(a, (u16)g_vm.reg[R_EAX]); else w32(a, g_vm.reg[R_EAX]); break; }
    case 0xA8: { u32 r = alu(4, getr8(0), imm(1), 1); (void)r; break; }  /* test al, imm8 */
    case 0xA9: { u32 r = alu(4, getr(0), immv(opsz), opsz); (void)r; break; }  /* test eax, imm */
    case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7:
        setr8(op - 0xB0, m8(g_vm.eip++));
        break;
    case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF:
        setr(op - 0xB8, immv(opsz));
        break;
    case 0xC2: { u32 n = m16(g_vm.eip); g_vm.eip += 2; g_vm.eip = pop32(); g_vm.reg[R_ESP] += n; break; }  /* ret imm16 */
    case 0xC3: g_vm.eip = pop32(); break;   /* ret */
    case 0xC6: { modrm_addr(&addr, &reg, &is_mem); u32 v = m8(g_vm.eip++); write_rm(addr, is_mem, 1, v); break; }  /* mov r/m8, imm8 */
    case 0xC7: { int sz2 = opsz; modrm_addr(&addr, &reg, &is_mem); u32 v = immv(sz2); write_rm(addr, is_mem, sz2, v); break; }  /* mov r/m, imm */
    case 0xC9: g_vm.reg[R_ESP] = g_vm.reg[R_EBP]; g_vm.reg[R_EBP] = pop32(); break;  /* leave */
    case 0xCC: g_vm.running = 0; break;  /* int3 */
    case 0xCD: { u32 v = m8(g_vm.eip++); (void)v; break; }  /* int imm */
    case 0xE8: { s32 rel = (s32)m32(g_vm.eip); g_vm.eip += 4; push32(g_vm.eip); g_vm.eip = (u32)((s32)g_vm.eip + rel); break; }  /* call rel32 */
    case 0xE9: { s32 rel = (s32)m32(g_vm.eip); g_vm.eip = (u32)((s32)(g_vm.eip + 4) + rel); break; }
    case 0xEB: { s8 rel = (s8)m8(g_vm.eip++); g_vm.eip = (u32)((s32)g_vm.eip + rel); break; }
    case 0xF4: g_vm.running = 0; break;  /* hlt */
    case 0xF5: g_vm.flags ^= FL_CF; break;
    case 0xF8: g_vm.flags &= ~FL_CF; break;
    case 0xF9: g_vm.flags |= FL_CF; break;
    case 0xFC: g_vm.flags &= ~FL_DF; break;
    case 0xFD: g_vm.flags |= FL_DF; break;
    case 0xF6: { /* group 3 byte */
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, 1);
        switch (reg) {
        case 0: case 1: { alu(4, v, imm(1), 1); break; }
        case 2: { u32 r = (u8)((u32)(u8)v * (u32)(u8)getr8(0)); setr8(0, r); break; }  /* not: mul8 */
        case 3: { /* imul8 */
            s32 r = (s32)(s8)v * (s32)(s8)getr8(0);
            g_vm.reg[0] = (g_vm.reg[0] & 0xFFFF0000) | (u16)r;
            break;
        }
        case 4: setr8(0, ~(u8)v); break;
        case 5: setr8(0, (u8)(-(s8)v)); break;
        case 6: { /* div8 */
            u32 num = g_vm.reg[0] & 0xFFFF;
            u32 d = v & 0xFF; if (!d) d = 1;
            g_vm.reg[0] = (g_vm.reg[0] & 0xFFFF0000) | ((num / d) & 0xFF) | (((num % d) & 0xFF) << 8);
            break;
        }
        case 7: { /* idiv8 */
            s32 num = (s16)(g_vm.reg[0] & 0xFFFF);
            s32 d = (s8)v; if (!d) d = 1;
            g_vm.reg[0] = (g_vm.reg[0] & 0xFFFF0000) | ((u8)(num / d)) | (((u8)(num % d)) << 8);
            break;
        }
        }
        break;
    }
    case 0xF7: { /* group 3 */
        int sz2 = opsz;
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, sz2);
        switch (reg) {
        case 0: case 1: { u32 i = immv(sz2); alu(4, v, i, sz2); break; }
        case 2: { /* not */ write_rm(addr, is_mem, sz2, ~v & (sz2==1?0xFF:(sz2==2?0xFFFF:0xFFFFFFFF))); break; }
        case 3: { /* neg */ u32 f = g_vm.flags; u32 r = alu(5, 0, v, sz2); if (v != 0) g_vm.flags |= FL_CF; else g_vm.flags &= ~FL_CF; write_rm(addr, is_mem, sz2, r); (void)f; break; }
        case 4: { /* mul */
            if (sz2 == 4) { u64 r = (u64)g_vm.reg[R_EAX] * (u64)v; g_vm.reg[R_EAX] = (u32)r; g_vm.reg[R_EDX] = (u32)(r >> 32); }
            else if (sz2 == 2) { u32 r = (u32)(g_vm.reg[R_EAX] & 0xFFFF) * (u32)(v & 0xFFFF); g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFF0000) | (r & 0xFFFF); g_vm.reg[R_EDX] = (g_vm.reg[R_EDX] & 0xFFFF0000) | ((r >> 16) & 0xFFFF); }
            else { u32 r = ((u8)g_vm.reg[R_EAX]) * ((u8)v); g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFFFF00) | (r & 0xFF); g_vm.reg[R_EDX] = (g_vm.reg[R_EDX] & 0xFFFFFF00) | ((r >> 8) & 0xFF); }
            break;
        }
        case 5: { /* imul */
            if (sz2 == 4) { s64 r = (s64)(s32)g_vm.reg[R_EAX] * (s64)(s32)v; g_vm.reg[R_EAX] = (u32)r; g_vm.reg[R_EDX] = (u32)((u64)r >> 32); }
            else if (sz2 == 2) { s32 r = (s32)(s16)g_vm.reg[R_EAX] * (s32)(s16)v; g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFF0000) | ((u32)r & 0xFFFF); g_vm.reg[R_EDX] = (g_vm.reg[R_EDX] & 0xFFFF0000) | (((u32)r >> 16) & 0xFFFF); }
            else { s16 r = (s16)(s8)g_vm.reg[R_EAX] * (s16)(s8)v; g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFFFF00) | ((u16)r & 0xFF); g_vm.reg[R_EDX] = (g_vm.reg[R_EDX] & 0xFFFFFF00) | (((u16)r >> 8) & 0xFF); }
            break;
        }
        case 6: { /* div */
            if (sz2 == 4) {
                u64 num = ((u64)g_vm.reg[R_EDX] << 32) | g_vm.reg[R_EAX];
                u32 d = v ? v : 1;
                g_vm.reg[R_EAX] = (u32)(num / d);
                g_vm.reg[R_EDX] = (u32)(num % d);
            } else if (sz2 == 2) {
                u32 num = ((g_vm.reg[R_EDX] & 0xFFFF) << 16) | (g_vm.reg[R_EAX] & 0xFFFF);
                u32 d = (v & 0xFFFF) ? (v & 0xFFFF) : 1;
                g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFF0000) | ((num / d) & 0xFFFF);
                g_vm.reg[R_EDX] = (g_vm.reg[R_EDX] & 0xFFFF0000) | ((num % d) & 0xFFFF);
            } else {
                u32 num = g_vm.reg[R_EAX] & 0xFFFF;
                u32 d = (v & 0xFF) ? (v & 0xFF) : 1;
                g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFF0000) | ((num / d) & 0xFF) | (((num % d) & 0xFF) << 8);
            }
            break;
        }
        case 7: { /* idiv */
            if (sz2 == 4) {
                s64 num = ((s64)(s32)g_vm.reg[R_EDX] << 32) | g_vm.reg[R_EAX];
                s32 d = (s32)v; if (!d) d = 1;
                g_vm.reg[R_EAX] = (u32)(s32)(num / d);
                g_vm.reg[R_EDX] = (u32)(s32)(num % d);
            } else if (sz2 == 2) {
                s32 num = ((s32)(s16)g_vm.reg[R_EDX] << 16) | (s32)(g_vm.reg[R_EAX] & 0xFFFF);
                s32 d = (s16)v; if (!d) d = 1;
                g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFF0000) | ((u32)(num / d) & 0xFFFF);
                g_vm.reg[R_EDX] = (g_vm.reg[R_EDX] & 0xFFFF0000) | ((u32)(num % d) & 0xFFFF);
            } else {
                s32 num = (s16)(g_vm.reg[R_EAX] & 0xFFFF);
                s32 d = (s8)v; if (!d) d = 1;
                g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFF0000) | ((u32)(num / d) & 0xFF) | (((u32)(num % d) & 0xFF) << 8);
            }
            break;
        }
        }
        break;
    }
    case 0xFE: { /* group 4 */
        modrm_addr(&addr, &reg, &is_mem);
        u32 v = read_rm(addr, is_mem, 1);
        u32 f = g_vm.flags;
        if (reg == 0) { u32 r = alu(0, v, 1, 1); g_vm.flags = (g_vm.flags & ~FL_CF) | (f & FL_CF); write_rm(addr, is_mem, 1, r); }
        else if (reg == 1) { u32 r = alu(5, v, 1, 1); g_vm.flags = (g_vm.flags & ~FL_CF) | (f & FL_CF); write_rm(addr, is_mem, 1, r); }
        break;
    }
    case 0xFF: { /* group 5 */
        int sz2 = opsz;
        modrm_addr(&addr, &reg, &is_mem);
        switch (reg) {
        case 0: { u32 f = g_vm.flags; u32 v = alu(0, read_rm(addr, is_mem, sz2), 1, sz2); g_vm.flags = (g_vm.flags & ~FL_CF) | (f & FL_CF); write_rm(addr, is_mem, sz2, v); break; }
        case 1: { u32 f = g_vm.flags; u32 v = alu(5, read_rm(addr, is_mem, sz2), 1, sz2); g_vm.flags = (g_vm.flags & ~FL_CF) | (f & FL_CF); write_rm(addr, is_mem, sz2, v); break; }
        case 2: { /* call r/m32 */
            u32 t = is_mem ? m32(addr) : g_vm.reg[addr];
            push32(g_vm.eip);
            g_vm.eip = t;
            break;
        }
        case 3: { /* call m16:32 */
            u32 t = is_mem ? m32(addr) : g_vm.reg[addr];
            push32(g_vm.eip); g_vm.eip = t; break;
        }
        case 4: { u32 t = is_mem ? m32(addr) : g_vm.reg[addr];  g_vm.eip = t; break; }     /* jmp r/m32 */
        case 5: { u32 t = is_mem ? m32(addr) : g_vm.reg[addr]; g_vm.eip = t; break; }
        case 6: { u32 v = read_rm(addr, is_mem, sz2); push32(v); break; }   /* push r/m */
        }
        break;
    }
    /* short conditional jumps */
    case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
    case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F: {
        s8 rel = (s8)m8(g_vm.eip++);
        if (cond(op & 0xF)) g_vm.eip = (u32)((s32)g_vm.eip + rel);
        break;
    }
    /* near conditional jumps (0F 8x) handled below */
    case 0xD6: g_vm.running = 1; break;  /* salc: ignore */
    case 0xD7: { /* xlat */
        g_vm.reg[R_EAX] = (g_vm.reg[R_EAX] & 0xFFFFFF00) | m8(g_vm.reg[R_EBX] + (g_vm.reg[R_EAX] & 0xFF));
        break;
    }
    case 0xE0: { s8 rel = (s8)m8(g_vm.eip++); if (--g_vm.reg[R_ECX] && !(g_vm.flags & FL_ZF)) g_vm.eip += rel; break; }   /* loopne */
    case 0xE1: { s8 rel = (s8)m8(g_vm.eip++); if (--g_vm.reg[R_ECX] && (g_vm.flags & FL_ZF)) g_vm.eip += rel; break; }    /* loope */
    case 0xE2: { s8 rel = (s8)m8(g_vm.eip++); if (--g_vm.reg[R_ECX]) g_vm.eip += rel; break; }   /* loop */
    case 0xE3: { s8 rel = (s8)m8(g_vm.eip++); if (!g_vm.reg[R_ECX]) g_vm.eip += rel; break; }    /* jecxz */
    case 0xF3: case 0xF2: { /* rep prefix: handled by string ops reading ECX; re-dispatch next op */
        u8 next = m8(g_vm.eip);
        if (next == 0x0F) {
            u8 b2 = m8(g_vm.eip + 1);
            if (opsz == 1) { g_vm.eip += 2; goto again; }  /* rep prefix ignored for now */
            (void)b2;
        }
        if (next >= 0xA4 && next <= 0xAF) { goto again; }  /* string ops loop on ECX themselves */
        g_vm.eip++; goto again;
    }
    case 0x0F: {
        u8 op2 = m8(g_vm.eip++);
        switch (op2) {
        case 0x0B: g_vm.running = 0; break;   /* ud2 */
        case 0x1F: { modrm_addr(&addr, &reg, &is_mem); break; }  /* nop r/m */
        case 0x31: { u32 rax = g_vm.reg[R_EAX]; g_vm.reg[R_EDX] = 0; g_vm.reg[R_EAX] = 0; (void)rax; break; }  /* rdtsc */
        case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
        case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F: {
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, sz2);
            if (cond(op2 & 0xF)) setr(reg, v);
            break;
        }
        case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87:
        case 0x88: case 0x89: case 0x8A: case 0x8B: case 0x8C: case 0x8D: case 0x8E: case 0x8F: {
            s32 rel = (s32)m32(g_vm.eip); g_vm.eip += 4;
            if (cond(op2 & 0xF)) g_vm.eip = (u32)((s32)g_vm.eip + rel);
            break;
        }
        case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:
        case 0x98: case 0x99: case 0x9A: case 0x9B: case 0x9C: case 0x9D: case 0x9E: case 0x9F: {
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, 1);
            setr8(reg, cond(op2 & 0xF) ? 1 : 0);
            (void)v;
            break;
        }
        case 0xA3: { /* bt r/m, r */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, sz2), bit = getr(reg) & (sz2 == 4 ? 31 : 15);
            if (v & (1u << bit)) g_vm.flags |= FL_CF; else g_vm.flags &= ~FL_CF;
            break;
        }
        case 0xA4: case 0xA5: { /* shld/shrd r/m, r, imm8/cl */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, sz2), src = getr(reg);
            u32 c = op2 == 0xA4 ? m8(g_vm.eip++) : (g_vm.reg[R_ECX] & 31);
            u32 r = v;
            if (c && c <= 31) {
                if (op2 == 0xA4) r = (v << c) | (src >> (32 - c));
                else r = (v >> c) | (src << (32 - c));
            }
            write_rm(addr, is_mem, sz2, r);
            g_vm.flags &= ~(FL_ZF|FL_SF);
            if (r == 0) g_vm.flags |= FL_ZF;
            break;
        }
        case 0xAB: { /* bts */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, sz2), bit = getr(reg) & (sz2 == 4 ? 31 : 15);
            if (v & (1u << bit)) g_vm.flags |= FL_CF; else g_vm.flags &= ~FL_CF;
            v |= (1u << bit);
            write_rm(addr, is_mem, sz2, v);
            break;
        }
        case 0xB3: { /* btr */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, sz2), bit = getr(reg) & (sz2 == 4 ? 31 : 15);
            if (v & (1u << bit)) g_vm.flags |= FL_CF; else g_vm.flags &= ~FL_CF;
            v &= ~(1u << bit);
            write_rm(addr, is_mem, sz2, v);
            break;
        }
        case 0xBB: { /* btc */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, sz2), bit = getr(reg) & (sz2 == 4 ? 31 : 15);
            if (v & (1u << bit)) g_vm.flags |= FL_CF; else g_vm.flags &= ~FL_CF;
            v ^= (1u << bit);
            write_rm(addr, is_mem, sz2, v);
            break;
        }
        case 0xBA: { /* bt/bts/btr/btc r/m, imm8 */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, sz2), bit = m8(g_vm.eip++) & (sz2 == 4 ? 31 : 15);
            if (v & (1u << bit)) g_vm.flags |= FL_CF; else g_vm.flags &= ~FL_CF;
            if (reg == 5) v |= (1u << bit);
            else if (reg == 6) v &= ~(1u << bit);
            else if (reg == 7) v ^= (1u << bit);
            if (reg != 4) write_rm(addr, is_mem, sz2, v);
            break;
        }
        case 0xAF: { /* imul r, r/m */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, sz2);
            setr(reg, imul_rm(getr(reg), v, sz2));
            break;
        }
        case 0xB6: case 0xB7: { /* movzx */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, op2 == 0xB6 ? 1 : 2);
            setr(reg, v);
            break;
        }
        case 0xBE: case 0xBF: { /* movsx */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, op2 == 0xBE ? 1 : 2);
            if (op2 == 0xBE) v = (u32)(s32)(s8)v; else v = (u32)(s32)(s16)v;
            setr(reg, v);
            break;
        }
        case 0xBC: case 0xBD: { /* bsf / bsr */
            int sz2 = opsz;
            modrm_addr(&addr, &reg, &is_mem);
            u32 v = read_rm(addr, is_mem, sz2);
            if (!v) { g_vm.flags |= FL_ZF; setr(reg, 0); }
            else {
                g_vm.flags &= ~FL_ZF;
                int r = 0;
                if (op2 == 0xBC) { while (!(v & 1)) { v >>= 1; r++; } }
                else { r = 31; while (!(v & 0x80000000)) { v <<= 1; r--; } }
                setr(reg, (u32)r);
            }
            break;
        }
        case 0xA2: { /* cpuid */
            u32 leaf = g_vm.reg[R_EAX];
            g_vm.reg[R_EAX] = g_vm.reg[R_EBX] = g_vm.reg[R_ECX] = g_vm.reg[R_EDX] = 0;
            if (leaf == 0) { g_vm.reg[R_EAX] = 1; g_vm.reg[R_EBX] = 0x756d7247; g_vm.reg[R_EDX] = 0x6e657247; g_vm.reg[R_ECX] = 0x6e75694c; }
            else if (leaf == 1) { g_vm.reg[R_EAX] = 0x00000600; g_vm.reg[R_EDX] = 0x00008001; }
            break;
        }
        default: {
            /* unhandled 0F opcode: halt to avoid infinite loop */
            serial_printf("[interp] unhandled 0F %x at %x\n", op2, g_vm.eip - 2);
            g_vm.running = 0;
            break;
        }
        }
        break;
    }
    default:
        serial_printf("[interp] unhandled opcode %x at eip %x\n", op, g_vm.eip - 1);
        g_vm.running = 0;
        break;
    }
}
