#!/usr/bin/env python3
"""Validate build/os.iso the way a legacy-BIOS El Torito consumer does.

Mirrors SeaBIOS src/cdrom.c:cdrom_boot() (its return codes 3..13 are what it
prints as "Boot failed: Could not read from CDROM (code %04x)"):
    read LBA 0x11 -> buffer[0]==0, signature "CD001\\x01EL TORITO SPECIFICATION"
    catalog LBA = le32 at +0x47
    catalog: [0]==1 header, [1]==0 platform, [0x1E..0x20]==55 AA, [0x20]==0x88
    media = [0x21] (2 = 1.44MB floppy emulation), load RBA = le32 at +0x28
"""
import struct, sys

def check(path):
    d = open(path, 'rb').read()
    S = 2048
    errs = []
    def chk(name, cond, extra=''):
        print(('PASS  ' if cond else 'FAIL  ') + name + (' ' + extra if extra else ''))
        if not cond: errs.append(name)

    chk('image is a whole number of 2048-byte sectors', len(d) % S == 0, '%d bytes' % len(d))
    pvd = d[16*S:17*S]
    chk('PVD @LBA16', pvd[0] == 1 and pvd[1:6] == b'CD001' and pvd[6] == 1)
    brvd = d[17*S:18*S]
    chk('El Torito BRVD @LBA17', brvd[0] == 0 and brvd[1:30] == b'CD001\x01EL TORITO SPECIFICATION',
        repr(brvd[1:30]))
    cat_lba = struct.unpack_from('<I', brvd, 0x47)[0]
    chk('catalog LBA inside the image', cat_lba * S + S <= len(d), 'lba=%d' % cat_lba)
    cat = d[cat_lba*S:(cat_lba+1)*S]
    chk('catalog header byte 0x01  (SeaBIOS ret 8)', cat[0] == 1, '(%#x)' % cat[0])
    chk('catalog platform 0x00    (ret 9)',  cat[1] == 0, '(%#x)' % cat[1])
    chk('catalog key 0x55AA       (ret 10)', cat[0x1E] == 0x55 and cat[0x1F] == 0xAA)
    w = struct.unpack_from('<16H', cat, 0)
    chk('catalog validation checksum sums to zero', (sum(w) & 0xFFFF) == 0)
    chk('bootable initial entry   (ret 11)', cat[0x20] == 0x88, '(%#x)' % cat[0x20])
    media = cat[0x21]
    chk('media type 2 (1.44MB floppy emulation)', media == 2, '(%d)' % media)
    lba = struct.unpack_from('<I', cat, 0x28)[0]
    chk('boot image RBA inside the image', lba * S + 512 <= len(d), 'lba=%d' % lba)
    boot = d[lba*S:lba*S+512]
    chk('boot image ends with 0x55AA', boot[510:512] == b'\x55\xaa', boot[510:512].hex())
    chk('boot image holds a full 1.44MB floppy', lba * S + 1474560 <= len(d))
    # The stage-1 boot sector must be the real one: jmp short + "KRNL" header
    # sits 9 sectors in (LBA 9 of the floppy), matching tools/mkimage.py.
    hdr = d[lba*S + 9*512: lba*S + 9*512 + 4]
    chk('floppy has the KRNL kernel header at LBA 9', hdr == b'KRNL', repr(hdr))
    return 0 if not errs else 1

if __name__ == '__main__':
    sys.exit(check(sys.argv[1] if len(sys.argv) > 1 else 'build/os.iso'))
