#!/usr/bin/env python3
"""Static checks on the real-mode boot chain (boot1 -> boot2 -> kernel).

The Unicorn harness never runs the bootloader (it pre-fills bootinfo and jumps
straight into the kernel), so nothing in the test suite caught the class of bug
that stopped the OS booting on real firmware:

  * bootinfo was written at physical 0x8000, which is exactly where stage 1
    loads stage 2 (4 KB) - the E820 loop overwrote its own code and hung.
  * stage 2's stack at 0x7000 collided with SeaBIOS's internal stack.
  * the VBE mode list named 0x115/0x114/0x112, which are 24/16/24 bpp modes on
    the Bochs/QEMU stdvga VBE - not 32 bpp, so no mode could ever match.
  * the >1 MB copy used a 16-bit ES:DI far pointer that wraps at 1 MB.

This script re-derives those facts from the built binaries and the sources.
"""
import re, struct, subprocess, sys, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

STAGE2_LOAD = 0x8000      # boot1 loads 8 sectors here (ES=0x0800, BX=0)
STAGE2_SECTORS = 8
SEABIOS_STACK = 0x7000    # BUILD_STACK_ADDR in seabios/src/config.h

errs = []
def chk(name, cond, extra=''):
    print(('PASS  ' if cond else 'FAIL  ') + name + ((' ' + extra) if extra else ''))
    if not cond:
        errs.append(name)

def syms(obj):
    out = subprocess.check_output(['nm', '-n', obj]).decode()
    d = {}
    for line in out.splitlines():
        p = line.split()
        if len(p) >= 3 and re.fullmatch(r'[0-9a-f]+', p[0]):
            d[p[2]] = int(p[0], 16)
    return d

def main():
    boot2_bin = os.path.join(ROOT, 'build/boot2.bin')
    boot2_obj = os.path.join(ROOT, 'build/boot2.o')
    for p in (boot2_bin, boot2_obj):
        if not os.path.exists(p):
            print('missing %s - run make first' % p)
            return 2

    img = open(boot2_bin, 'rb').read()
    chk('stage 2 fits the 8 sectors stage 1 loads', len(img) <= STAGE2_SECTORS * 512,
        '(%d bytes, max %d)' % (len(img), STAGE2_SECTORS * 512))

    s = syms(boot2_obj)
    end = STAGE2_LOAD + len(img)

    # --- bootinfo must not overlap stage 2's load range (the original bug) ---
    src = open(os.path.join(ROOT, 'boot/boot2.S')).read()
    m = re.search(r'#define\s+BOOTINFO\s+(0x[0-9a-fA-F]+)', src)
    chk('BOOTINFO is a named constant in boot2.S', m is not None)
    bootinfo = int(m.group(1), 16) if m else 0
    bootinfo_end = bootinfo + 816
    chk('bootinfo does not overlap stage 2 at 0x%X..0x%X' % (STAGE2_LOAD, end),
        bootinfo_end <= STAGE2_LOAD or bootinfo >= end,
        'bootinfo 0x%X..0x%X' % (bootinfo, bootinfo_end))

    # --- stage 2's stack must not collide with SeaBIOS's internal stack ---
    ms = re.search(r'movw\s+\$(0x[0-9a-fA-F]+)[,\s]+%sp', src)
    sp = int(ms.group(1), 16) if ms else 0
    chk('stage 2 stack (SP=0x%X) is clear of SeaBIOS stack 0x%X' % (sp, SEABIOS_STACK),
        sp != SEABIOS_STACK and not (sp > SEABIOS_STACK - 0x800 and sp <= SEABIOS_STACK))
    chk('stage 2 stack is clear of the bootinfo block', not (bootinfo <= sp <= bootinfo_end))

    # --- VBE: every mode in the list must be a 32bpp mode of the stdvga VBE ---
    # SeaBIOS vgasrc/svgamodes.c: 32bpp modes are 0x140-0x14c, 0x177, ... (the
    # "other modes" group); the 0x1xx group has no 32bpp entries at all.
    ml = re.search(r'^mode_list:(.*?)^do_vbe:', src, re.M | re.S)
    body = ml.group(1) if ml else ''
    body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)   # strip block comments
    mode_list = [int(x, 16) for x in re.findall(r'\.word\s+(0x[0-9a-fA-F]+)', body)]
    mode_list = [x for x in mode_list if x != 0xFFFF]
    chk('mode list is non-empty', len(mode_list) > 0, '(%s)' % ', '.join(hex(x) for x in mode_list))
    bad = [hex(x) for x in mode_list if not (0x140 <= x <= 0x14c or 0x175 <= x <= 0x17f)]
    chk('all VBE modes are from the stdvga 32bpp set', not bad, '(%s)' % ', '.join(bad))

    # --- VBE: mode info field offsets must match struct vbe_mode_info ---
    # 0x10 bytes_per_scanline, 0x12 xres, 0x14 yres, 0x19 bpp, 0x28 phys_base
    offs = {
        'pitch':   re.search(r'0x9200\+(\d+).*scanline|0x9200\+(\d+),\s*%eax\s*/\* BytesPerScanLine', src),
        'width':   re.search(r'0x9200\+(\d+).*XResolution', src),
        'height':  re.search(r'0x9200\+(\d+).*YResolution', src),
        'bpp':     re.search(r'0x9200\+(\d+).*/\*\s*bpp\s*\*/', src),
        'physbase':re.search(r'0x9200\+(\d+).*phys base', src),
    }
    want = {'pitch': 0x10, 'width': 0x12, 'height': 0x14, 'bpp': 0x19, 'physbase': 0x28}
    for k, rx in offs.items():
        got = None
        if rx:
            got = next((int(g) for g in rx.groups() if g), None)
        chk('VBE mode-info offset for %s is 0x%02X' % (k, want[k]), got == want[k], '(got %s)' % (got,))

    # --- stage 2 must not copy to >=1MB with a 16-bit ES:DI pair ---
    has_int15_87 = 'movb $0x87, %ah' in src and 'int $0x15' in src
    chk('>1MB copies use the BIOS INT 15h/AH=87h block move', has_int15_87)
    chk('no raw 16-bit ES:DI copy to copy_dst remains',
        'movw %ax, %di\n    andw $0x000F, %di' not in src)

    # --- no INT 13h AH=0x42 (extended read) on the emulated floppy ---
    # SeaBIOS handle_13() rejects ah > 0x16 for the El Torito floppy-emulated
    # drive ("Only old-style commands supported" -> disk_13XX -> CF=1), so an
    # extended read fails outright on a CD-ROM boot.
    code_only = re.sub(r'/\*.*?\*/', '', src, flags=re.S)   # ignore comments
    no42 = re.search(r'movb\s+\$0x42,\s*%ah', code_only) is None
    chk('stage 2 uses CHS INT 13h reads, not AH=0x42 extended reads', no42)
    chk('stage 2 has a CHS read helper', re.search(r'^read_sectors:', src, re.M) is not None)

    # --- the protected-mode handoff must jump to an immediate, not load one ---
    chk('pm_entry jumps to 0x100000 as an immediate',
        re.search(r'movl\s+\$0x100000,\s*%eax', src) is not None and
        re.search(r'movl\s+0x100000,\s*%eax', src) is None)

    # --- kernel: heap must start above the kernel's own BSS ---
    kelf = os.path.join(ROOT, 'build/kernel.elf')
    if os.path.exists(kelf):
        ks = syms(kelf)
        ksym = subprocess.check_output(['nm', kelf]).decode()
        m2 = re.search(r'^([0-9a-f]+) B __bss_end$', ksym, re.M)
        bss_end = int(m2.group(1), 16) if m2 else 0
        kmain = open(os.path.join(ROOT, 'kernel/kmain.c')).read()
        hard = re.search(r'heap_init\(\s*(0x[0-9a-fA-F]+)\s*,', kmain)
        if hard:
            start = int(hard.group(1), 16)
            chk('kernel heap start (0x%X) is above __bss_end (0x%X)' % (start, bss_end),
                start >= bss_end)
        else:
            chk('kernel heap is derived from __bss_end', '__bss_end' in kmain)
    return 1 if errs else 0

def check_push_pop(src_path):
    """Every routine must pop exactly what it pushes, in reverse order.

    The hang on the second real-firmware boot was a mismatched pop in
    print16: it pushed ax, ds, bx, si and popped ds, si, bx, ax, which left
    DS = the message address.  do_vbe then read the VBE mode list through the
    wrong DS and looped forever without printing anything.
    """
    lines = open(src_path).read().splitlines()
    funcs, cur, name = {}, [], None
    for ln in lines:
        if re.match(r'^[A-Za-z_][A-Za-z0-9_]*:\s*(/\*.*)?$', ln):
            if name:
                funcs[name] = cur
            name = ln.split(':')[0]
            cur = []
        elif name:
            cur.append(ln)
    if name:
        funcs[name] = cur

    bad = []
    for fname, body in funcs.items():
        stack = []
        for ln in body:
            code = re.sub(r'/\*.*?\*/', '', ln).split(';')[0]
            m = re.match(r'\s*(pushw|pushl|push|pushf|pusha)\b\s*(.*)', code)
            if m:
                op = m.group(2).strip()
                if m.group(1) in ('pushf', 'pusha'):
                    op = m.group(1)
                if op:
                    stack.append(op)
                continue
            m = re.match(r'\s*(popw|popl|pop|popf|popa)\b\s*(.*)', code)
            if m:
                op = m.group(2).strip()
                if m.group(1) in ('popf', 'popa'):
                    op = m.group(1).replace('pop', 'push')
                if not stack:
                    bad.append('%s: pop %s with nothing pushed' % (fname, op))
                elif stack[-1] != op:
                    bad.append('%s: pop %s but top of stack is %s' % (fname, op, stack[-1]))
                else:
                    stack.pop()
        if stack:
            bad.append('%s: %d value(s) left on the stack (%s)'
                       % (fname, len(stack), ', '.join(stack)))
    return bad




if __name__ == '__main__':
    rc = main()
    _pp = check_push_pop(os.path.join(ROOT, 'boot/boot2.S'))
    chk('stage 2 push/pop pairs are balanced', not _pp, '; '.join(_pp[:3]))
    sys.exit(1 if (errs or rc) else 0)
