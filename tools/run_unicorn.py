#!/usr/bin/env python3
"""Run the freestanding test harness under Unicorn with the real ramdisk image."""
import struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_MEM_INVALID
from unicorn.x86_const import *

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, 'build')
HARNESS = os.path.join(BUILD, 'test', 'harness.bin')

def main():
    code = open(HARNESS, 'rb').read()
    img = open(os.path.join(BUILD, 'os.img'), 'rb').read()
    ksecs = struct.unpack_from('<I', img, 9*512 + 4)[0]
    fs_lba = 10 + ksecs
    fs_sectors = len(img)//512 - fs_lba
    fs = img[fs_lba*512:fs_lba*512+fs_sectors*512]
    print('fs starts at LBA', fs_lba)
    mu = Uc(UC_ARCH_X86, UC_MODE_32)
    mu.mem_map(0x00000000, 0x100000)        # 0..1MB: bootinfo at 0x8000 (harness code at 0x10000)
    mu.mem_map(0x00100000, 0x00600000)      # 1MB..7MB: heap (3MB..8MB used)
    mu.mem_map(0x00800000, 0x00200000)      # ramdisk at 8MB (2MB region)
    mu.mem_map(0x01000000, 0x01000000)      # 16MB..32MB: app images (winmine loads at its preferred 0x01000000)
    mu.mem_map(0x04000000, 0x00400000)      # framebuffer 4MB
    mu.mem_map(0x02000000, 0x01000000)      # app virtual region (our own pe apps)
    mu.mem_map(0x05000000, 0x01000000)      # extra app/heap region
    mu.mem_map(0x00F00000, 0x00010000) if False else None
    mu.reg_write(UC_X86_REG_ESP, 0x005F0000)
    mu.mem_write(0x00010000, code)
    mu.mem_write(0x00800000, fs)
    FB = 0x04000000
    bi = struct.pack('<IIIIIIII', 0x4F42574F, 0x115, FB, 640, 480, 32, 2560, 0)
    mu.mem_write(0x8000, bi)
    mu.mem_write(0x8000 + 808, struct.pack('<II', 0x00800000, len(fs)))
    # test script from environment
    app = os.environ.get('APP', 'notepad.exe').encode()
    if app == b'-': app = b''
    mu.mem_write(0x9000, app + b'\0')
    clicks = []
    for part in os.environ.get('CLICKS', '').split(';'):
        part = part.strip()
        if part:
            x, y, b = (list(map(int, part.split(','))) + [1])[:3]
            clicks.append((x, y, b))
    for i, (x, y, b) in enumerate(clicks[:170]):
        mu.mem_write(0x9020 + i * 12, struct.pack('<III', x, y, b))
    mu.mem_write(0x9A20, struct.pack('<I', len(clicks)))
    entry = 0x00010000  # test_main is at start of .text
    # find test_main address from ELF symbol
    elf = open(os.path.join(BUILD, 'test', 'harness.elf'), 'rb').read()
    import subprocess
    out = subprocess.check_output(['nm', os.path.join(BUILD, 'test', 'harness.elf')]).decode()
    for line in out.splitlines():
        if line.endswith(' test_main'):
            entry = int(line.split()[0], 16)
    print('harness entry', hex(entry), 'code', len(code), 'fs', len(fs))
    try:
        mu.emu_start(entry, 0, timeout=int(os.environ.get("EMU_TIMEOUT","120"))*1000000)
    except Exception as e:
        print('emu stopped:', e, 'eip', hex(mu.reg_read(UC_X86_REG_EIP)))
        try:
            sp = mu.reg_read(UC_X86_REG_ESP)
            st = struct.unpack_from('<16I', bytes(mu.mem_read(sp, 64)))
            print('  stack:', ' '.join('%x' % v for v in st))
        except Exception as e2: print('  stack read failed', e2)
        print('  eax=%x ebx=%x ecx=%x edx=%x esi=%x edi=%x ebp=%x esp=%x' % (
            mu.reg_read(UC_X86_REG_EAX), mu.reg_read(UC_X86_REG_EBX), mu.reg_read(UC_X86_REG_ECX),
            mu.reg_read(UC_X86_REG_EDX), mu.reg_read(UC_X86_REG_ESI), mu.reg_read(UC_X86_REG_EDI),
            mu.reg_read(UC_X86_REG_EBP), mu.reg_read(UC_X86_REG_ESP)))
    if os.environ.get('DEBUG_MEM'):
        for a in os.environ['DEBUG_MEM'].split(','):
            v = struct.unpack('<I', bytes(mu.mem_read(int(a,16), 4)))[0]
            print('mem[%s] = %#x (%d)' % (a, v, v))
    if os.environ.get('DUMP_BMP'):
        out = subprocess.check_output(['nm', os.path.join(BUILD,'test','harness.elf')]).decode()
        for line in out.splitlines():
            if ' gbmps' in line:
                addr = int(line.split()[0],16)
                raw = bytes(mu.mem_read(addr, 64*16))
                for i in range(4):
                    used,w,h,px = struct.unpack_from('<IiiI', raw, i*16)
                    print('gbmp[%d] used=%d %dx%d px=%#x' % (i,used,w,h,px))
                    if used and px and i < 2:
                        px_raw = bytes(mu.mem_read(px, w*h*4))
                        for yy in range(min(h,16)):
                            row=[]
                            for xx in range(min(w,16)):
                                v=struct.unpack_from('<I',px_raw,(yy*w+xx)*4)[0]
                                row.append('%06x'%v)
                            print('   ', ' '.join(row))
    # dump serial buffer: find test_out via symbol
    for line in out.splitlines():
        if line.endswith(' test_out'):
            addr = int(line.split()[0], 16); break
    raw = mu.mem_read(addr, 4096)
    txt = raw.split(b'\0')[0].decode('latin1')
    raw2 = mu.mem_read(addr, 65536)
    print('---- serial ----')
    print(raw2.split(b'\0')[0].decode('latin1'))
    print('---- end ----')
    if os.environ.get('SHOT'):
        pass
    if os.environ.get('DUMP_FB', '1') == '1':
        fb = bytes(mu.mem_read(FB, 640*480*4))
        open(os.path.join(BUILD, 'test', 'framebuffer.bin'), 'wb').write(fb)
        ppm = b'P6\n640 480\n255\n' + bytes(b for i in range(0, len(fb), 4) for b in (fb[i+2], fb[i+1], fb[i]))
        open(os.path.join(BUILD, 'test', 'screen.ppm'), 'wb').write(ppm)

if __name__ == '__main__':
    main()
