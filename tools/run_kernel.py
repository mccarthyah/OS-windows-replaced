#!/usr/bin/env python3
"""Boot the REAL kernel binary under Unicorn and drive it like the VM.

Unlike tools/run_unicorn.py (freestanding harness), this loads build/kernel.bin
at 1 MB, fills the bootinfo block exactly as stage 2 does, starts at _start,
emulates the LFB/COM1/PIT and lets the real kernel main loop run.  Mouse state
is written directly into the kernel's mouse_x/mouse_y/mouse_buttons globals
(same values the PS/2 IRQ handler would produce).

It exists because the freestanding harness (tools/run_unicorn.py) runs the
kernel sources with no interrupts, no window manager and a much larger heap -
two real bugs (the _acmdln data import and the GDI object leak across app
launches) only showed up when the actual kernel binary was driven.

Env:
  FBW/FBH      framebuffer size (default 1024x768, the VM's VBE mode 0x144)
  FB_ADDR      LFB physical address (default 0x04000000; QEMU stdvga 0xFD000000)
  ICON         desktop icon to click once: notepad|mines|winmine
  LAUNCH_SEQ   comma-separated desktop icons to click in order (winmine,winmine)
  CLICKS       "x,y,b;..." mouse clicks, starting at loop CLICK_BASE (default 40)
  MOUSE_MOVE   wiggle the mouse over the board (exercises cursor repaints)
  REAL_STACK   use the kernel's real 64 KB BSS stack instead of a scratch one
  REAL_IRQ     deliver IRQ0 through the real isr_stub_32 instead of just ticking
  STOP_LOOP    stop after this many main-loop iterations
  CLICK_BASE   first loop iteration for CLICKS (default 40)
  UNMAPPED     hex byte to fill unmapped pages with instead of faulting
               (real hardware reads 0x00/0xFF there rather than trapping)
  TRACE        enable the interpreter's API call trace
  EMU_TIMEOUT  seconds (default 100)
"""
import os, struct, sys, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE, UC_HOOK_INSN, UC_HOOK_MEM_INVALID
from unicorn.x86_const import *

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, 'build')


def sym(elf, name):
    out = subprocess.check_output(['nm', elf]).decode()
    for line in out.splitlines():
        p = line.split()
        if len(p) == 3 and p[2] == name:
            return int(p[0], 16)
    return None


def main():
    W = int(os.environ.get('FBW', '1024'))
    H = int(os.environ.get('FBH', '768'))
    kbin = open(os.path.join(BUILD, 'kernel.bin'), 'rb').read()
    img = open(os.path.join(BUILD, 'os.img'), 'rb').read()
    ksecs = struct.unpack_from('<I', img, 9 * 512 + 4)[0]
    fs_lba = 10 + ksecs
    fs = img[fs_lba * 512:]
    elf = os.path.join(BUILD, 'kernel.elf')
    mu = Uc(UC_ARCH_X86, UC_MODE_32)
    mu.mem_map(0x00000000, 0x100000)
    mu.mem_map(0x00100000, 0x00600000)
    mu.mem_map(0x00800000, 0x00200000)
    mu.mem_map(0x01000000, 0x01000000)
    mu.mem_map(0x02000000, 0x01000000)
    FB = int(os.environ.get('FB_ADDR', '0x04000000'), 16)
    mu.mem_map(FB, 0x01000000)
    mu.mem_write(0x00100000, kbin)
    mu.mem_write(0x00800000, fs)
    bi = struct.pack('<IIIIIIII', 0x4F42574F, 0x144 if (W, H) == (1024, 768) else 0x115,
                     FB, W, H, 32, W * 4, 0)
    mu.mem_write(0x600, bi)
    mu.mem_write(0x600 + 808, struct.pack('<II', 0x00800000, len(fs)))
    mu.mem_write(0x500, b'\x00')
    if os.environ.get('TRACE'):
        a = sym(elf, 'api_trace')
        if a: mu.mem_write(a, b'\x01\x00\x00\x00')
    mu.reg_write(UC_X86_REG_ESP, 0x005F0000)

    serial_out = bytearray()

    def on_in(mu, port, size, ud):
        if port == 0x3FD:
            return 0x60
        if port == 0x64:
            return 0
        if port == 0x60:
            return 0
        if port in (0x21, 0xA1):
            return 0xFF
        return 0

    def on_out(mu, port, size, value, ud):
        if port == 0x3F8:
            serial_out.append(value & 0xFF)

    mu.hook_add(UC_HOOK_INSN, on_in, None, 1, 0, UC_X86_INS_IN)
    mu.hook_add(UC_HOOK_INSN, on_out, None, 1, 0, UC_X86_INS_OUT)

    timer_ticks = sym(elf, 'timer_ticks')
    mouse_x = sym(elf, 'mouse_x')
    mouse_y = sym(elf, 'mouse_y')
    mouse_buttons = sym(elf, 'mouse_buttons')
    # The main loop ends in `hlt; jmp loop`: hook that hlt.  It is the only
    # f4/eb pair within kmain, so locate it by pattern.
    kmain = sym(elf, 'kmain')
    code = bytes(mu.mem_read(kmain, 0x200))
    idx = code.find(b'\xf4\xeb')
    hlt_addr = kmain + idx if idx >= 0 else None
    print('kernel loaded; kmain=%#x hlt=%#x ticks=%#x mouse=(%#x,%#x,%#x)' %
          (kmain, hlt_addr or 0, timer_ticks, mouse_x, mouse_y, mouse_buttons))

    # click script: desktop icon first, then CLICKS
    ICONS = {'notepad': (40, 40), 'mines': (40, 120), 'winmine': (40, 200)}
    launches = [x for x in os.environ.get('LAUNCH_SEQ', '').split(',') if x]
    icon = os.environ.get('ICON', '')
    clicks = []
    for part in os.environ.get('CLICKS', '').split(';'):
        part = part.strip()
        if part:
            x, y, b = (list(map(int, part.split(','))) + [1])[:3]
            clicks.append((x, y, b))

    state = {'loop': 0}

    def set_mouse(x, y, b):
        mu.mem_write(mouse_x, struct.pack('<i', x))
        mu.mem_write(mouse_y, struct.pack('<i', y))
        mu.mem_write(mouse_buttons, struct.pack('<i', b))

    def do_loop_actions(n):
        mu.mem_write(timer_ticks, struct.pack('<I', n & 0xFFFFFFFF))
        if os.environ.get('MOUSE_MOVE') and n > 20:
            # Wiggle the mouse over the board like a user would: every loop
            # the cursor restore path repaints whatever window is under it.
            mx = 120 + (n % 80)
            my = 160 + ((n * 7) % 120)
            set_mouse(mx, my, 0)
        for li, nm in enumerate(launches):
            t = 3 + li * 25
            if n == t: set_mouse(ICONS[nm][0], ICONS[nm][1], 0)
            if n == t + 1: set_mouse(ICONS[nm][0], ICONS[nm][1], 1)
            if n == t + 2: set_mouse(ICONS[nm][0], ICONS[nm][1], 0)
        if n == 3 and icon:
            set_mouse(ICONS[icon][0], ICONS[icon][1], 0)
        if n == 4 and icon:
            set_mouse(ICONS[icon][0], ICONS[icon][1], 1)
        if n == 6 and icon:
            set_mouse(ICONS[icon][0], ICONS[icon][1], 0)
        base = int(os.environ.get('CLICK_BASE', '40'))
        for i, (x, y, b) in enumerate(clicks):
            t0 = base + i * 12
            if n == t0: set_mouse(x, y, 0)
            if n == t0 + 1: set_mouse(x, y, b)
            if n == t0 + 3: set_mouse(x, y, 0)

    isr32 = sym(elf, 'isr_stub_32')

    def on_hlt(mu, addr, size, ud):
        # Treat every hlt as "PIT fired": advance the kernel clock one tick and
        # drive the input script, then skip the hlt instruction.
        state['loop'] += 1
        do_loop_actions(state['loop'])
        stop = int(os.environ.get('STOP_LOOP', '0'))
        if stop and state['loop'] >= stop:
            mu.emu_stop()
            return
        resume = addr + 1
        if isr32 and os.environ.get('REAL_IRQ'):
            # Deliver IRQ0 through the real ISR: push EFLAGS/CS/EIP like the
            # CPU does on an interrupt gate and jump to isr_stub_32.
            esp = mu.reg_read(UC_X86_REG_ESP)
            eflags = mu.reg_read(UC_X86_REG_EFLAGS) & ~0x200
            esp -= 4; mu.mem_write(esp, struct.pack('<I', eflags))
            esp -= 4; mu.mem_write(esp, struct.pack('<I', 0x08))
            esp -= 4; mu.mem_write(esp, struct.pack('<I', resume))
            mu.reg_write(UC_X86_REG_ESP, esp)
            mu.reg_write(UC_X86_REG_EIP, isr32)
            return
        mu.reg_write(UC_X86_REG_EIP, resume)

    if hlt_addr:
        mu.hook_add(UC_HOOK_CODE, on_hlt, None, hlt_addr, hlt_addr)

    unmapped_fill = os.environ.get('UNMAPPED')
    if unmapped_fill is not None:
        # Real hardware never faults on a plain RAM read: inside the PCI hole
        # (or beyond installed RAM) the bus floats to 0xFF / 0x00.  Emulate
        # that by mapping the touched page on demand and filling it.
        fill = int(unmapped_fill, 16) & 0xFF
        from unicorn import UC_HOOK_MEM_READ_UNMAPPED, UC_HOOK_MEM_WRITE_UNMAPPED
        pages = set()
        def map_page(addr):
            page = addr & ~0xFFF
            if page in pages: return
            try:
                mu.mem_map(page, 0x1000)
                mu.mem_write(page, bytes([fill]) * 0x1000)
                pages.add(page)
                if len(pages) <= 8:
                    print('  (mapped page %#x filled with %#x)' % (page, fill))
            except Exception as e:
                print('  map_page failed', hex(page), e)
        def on_unmapped_read(mu, access, addr, size, value, ud):
            map_page(addr)
            return True
        def on_unmapped_write(mu, access, addr, size, value, ud):
            map_page(addr)
            return True
        mu.hook_add(UC_HOOK_MEM_READ_UNMAPPED, on_unmapped_read)
        mu.hook_add(UC_HOOK_MEM_WRITE_UNMAPPED, on_unmapped_write)
    else:
        def on_invalid(mu, access, addr, size, value, ud):
            print('INVALID MEM access=%d addr=%#x size=%d eip=%#x' %
                  (access, addr, size, mu.reg_read(UC_X86_REG_EIP)))
            return False
        mu.hook_add(UC_HOOK_MEM_INVALID, on_invalid)

    # Install a flat GDT (entry.S loads DS/ES/FS/GS = 0x10, CS = already set)
    # and enter kmain with bootinfo on the stack, as _start does.
    gdt = struct.pack('<QQQQ',
        0,
        0x00CF9A000000FFFF,   # 0x08: code 0..4G
        0x00CF92000000FFFF,   # 0x10: data 0..4G
        0)
    mu.mem_write(0x5000, gdt)
    mu.reg_write(UC_X86_REG_GDTR, (0, 0x5000, len(gdt) - 1, 0))
    for r in (UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_FS, UC_X86_REG_GS, UC_X86_REG_SS):
        mu.reg_write(r, 0x10)
    mu.reg_write(UC_X86_REG_CS, 0x08)
    # kmain(bootinfo): push arg, push fake return
    kstack = sym(elf, 'kstack_top')
    sp = kstack if (kstack and os.environ.get('REAL_STACK')) else 0x005F0000
    if os.environ.get('REAL_STACK'):
        print('using the real kernel stack: top %#x (64 KB)' % sp)
    sp -= 4; mu.mem_write(sp, struct.pack('<I', 0x00000600))
    sp -= 4; mu.mem_write(sp, struct.pack('<I', 0))
    mu.reg_write(UC_X86_REG_ESP, sp)
    entry = kmain
    timeout = int(os.environ.get('EMU_TIMEOUT', '100')) * 1000000
    try:
        mu.emu_start(entry, 0, timeout=timeout, count=int(os.environ.get('INSNS', '3000000000')))
    except Exception as e:
        print('emu stopped:', e, 'eip', hex(mu.reg_read(UC_X86_REG_EIP)))
    print('loops:', state['loop'])
    for nm in ('g_vm', 'app_running', 'g_app_img', 'g_app_base', 'g_fs_base', 'win_start', 'win_active', 'mouse_x', 'mouse_y', 'mouse_buttons'):
        a = sym(elf, nm)
        if a is None: continue
        if nm == 'g_vm':
            raw = mu.mem_read(a, 64)
            regs = struct.unpack_from('<8I', bytes(raw), 0)
            eip, fl, run, ec, ab, blk, wk = struct.unpack_from('<7I', bytes(raw), 32)
            print('g_vm regs', ' '.join('%x' % v for v in regs), 'eip=%x flags=%x running=%d ec=%d api_base=%x blocked=%d wake=%d' % (eip, fl, run, ec, ab, blk, wk))
        else:
            print(nm, '=', hex(struct.unpack('<I', bytes(mu.mem_read(a, 4)))[0]))
    open(os.path.join(BUILD, 'kernel_serial.txt'), 'wb').write(bytes(serial_out))
    print('---- serial ----')
    print(serial_out.decode('latin1')[-1500:])
    print('---- end ----')
    fb = bytes(mu.mem_read(FB, W * H * 4))
    open(os.path.join(BUILD, 'kernel_fb.bin'), 'wb').write(fb)
    ppm = b'P6\n%d %d\n255\n' % (W, H) + bytes(b for i in range(0, len(fb), 4) for b in (fb[i + 2], fb[i + 1], fb[i]))
    open(os.path.join(BUILD, 'kernel_screen.ppm'), 'wb').write(ppm)
    print('framebuffer dumped to build/kernel_screen.ppm')


if __name__ == '__main__':
    main()
