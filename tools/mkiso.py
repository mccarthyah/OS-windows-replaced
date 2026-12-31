#!/usr/bin/env python3
"""Build a minimal El Torito bootable ISO 9660 image with a 1.44MB floppy
emulation boot image (specification: 1.44 MB floppy emulation).

Usage: mkiso.py <boot_floppy.img> <out.iso>
"""
import sys, struct

SECTOR = 2048

def both16(v): return struct.pack('<H', v) + struct.pack('>H', v)
def both32(v): return struct.pack('<I', v) + struct.pack('>I', v)

def dir_record(name8, extent, size, flags, name_bytes=None):
    nb = name_bytes if name_bytes is not None else name8
    rec_len = 33 + len(nb)
    if rec_len % 2: rec_len += 1
    r = bytearray(rec_len)
    r[0] = rec_len
    r[1] = 0
    r[2:10] = both32(extent)
    r[10:18] = both32(size)
    r[18:25] = bytes([126, 1, 1, 0, 0, 0, 0])    # date
    r[25] = flags
    r[26] = 0; r[27] = 0
    r[28:32] = both16(1)
    r[32] = len(nb)
    r[33:33+len(nb)] = nb
    return bytes(r)

def main():
    img_path, out_path = sys.argv[1], sys.argv[2]
    floppy = open(img_path, 'rb').read()
    floppy_sectors = (len(floppy) + SECTOR - 1) // SECTOR

    pvd_lba = 16            # Primary Volume Descriptor
    brvd_lba = 17           # Boot Record Volume Descriptor (El Torito)
    term_lba = 18           # Volume Descriptor Set Terminator
    boot_catalog_lba = 19   # Boot Catalog
    root_lba = 20           # root directory
    boot_image_lba = 21     # 1.44MB floppy-emulation boot image
    total = boot_image_lba + floppy_sectors
    # pad to full sectors
    iso = bytearray(total * SECTOR)

    # ---- Primary Volume Descriptor ----
    pvd = bytearray(SECTOR)
    pvd[0] = 1
    pvd[1:6] = b'CD001'
    pvd[6] = 1
    pvd[8:40] = b'LINUX'.ljust(32, b' ')
    pvd[40:72] = b'OS-WINDOWS-REPLACED'.ljust(32, b' ')
    pvd[80:88] = both32(total)
    pvd[120:124] = both16(1)
    pvd[124:128] = both16(1)
    pvd[128:132] = both16(SECTOR // 256)
    pvd[132:140] = both32(10)
    pvd[140:144] = struct.pack('<I', root_lba)
    pvd[144:148] = struct.pack('>I', root_lba)   # path table (BE) - same LBA here
    pvd[148:152] = struct.pack('<I', root_lba)   # optional path table (LE)
    pvd[152:156] = struct.pack('>I', root_lba)   # optional path table (BE)
    pvd[156:190] = dir_record(b'\0', root_lba, SECTOR, 2, name_bytes=b'\0')
    pvd[881] = 1
    iso[pvd_lba*SECTOR:(pvd_lba+1)*SECTOR] = pvd

    # ---- Volume Descriptor Set Terminator ----
    term = bytearray(SECTOR)
    term[0] = 0xFF
    term[1:6] = b'CD001'
    term[6] = 1
    iso[term_lba*SECTOR:(term_lba+1)*SECTOR] = term

    # ---- Boot Record Volume Descriptor (El Torito) ----
    brvd = bytearray(SECTOR)
    brvd[0] = 0
    brvd[1:6] = b'CD001'
    brvd[6] = 1
    brvd[7:39] = b'EL TORITO SPECIFICATION'.ljust(32, b'\0')
    struct.pack_into('<I', brvd, 71, boot_catalog_lba)
    # place at LBA 17? Standard: boot record at 17, terminator after. To keep
    # numbering simple, put the boot record at LBA 17 and terminator at LBA 15?
    # Correct order: 16=PVD, 17=Boot Record, 18=terminator... Use: 16 PVD,
    # 17 boot record, 18 terminator, 19 catalog, 20 boot image, 21 root dir.
    iso = bytearray((21 + floppy_sectors + 1) * SECTOR)
    term2 = bytearray(SECTOR); term2[0] = 0xFF; term2[1:6] = b'CD001'; term2[6] = 1
    iso[16*SECTOR:17*SECTOR] = pvd
    iso[17*SECTOR:18*SECTOR] = brvd
    iso[18*SECTOR:19*SECTOR] = term2

    # ---- Boot catalog ----
    cat = bytearray(SECTOR)
    # validation entry (32 bytes)
    cat[0] = 1                     # header id
    cat[1] = 0                     # platform 80x86
    cat[2:4] = b'\0\0'
    cat[4:28] = b'OS-WINDOWS-REPLACED'.ljust(24, b'\0')
    cat[30] = 0x55; cat[31] = 0xAA      # validation key, set before the sum
    struct.pack_into('<H', cat, 28, 0)   # checksum placeholder
    cs = 0
    for i in range(0, 32, 2):
        cs = (cs + struct.unpack_from('<H', cat, i)[0]) & 0xFFFF
    cs = (-cs) & 0xFFFF
    struct.pack_into('<H', cat, 28, cs)  # ... so the 16 words sum to zero
    # initial/default entry (32 bytes at offset 32)
    e = 32
    cat[e] = 0x88                  # bootable
    cat[e+1] = 0x02                # 1.44MB floppy emulation
    cat[e+2] = 0; cat[e+3] = 0
    cat[e+4] = 0; cat[e+5] = 0
    struct.pack_into('<H', cat, e + 6, 1)   # sectors to load (1 for emulation)
    struct.pack_into('<I', cat, e + 8, boot_image_lba)  # load RBA
    iso[boot_catalog_lba*SECTOR:(boot_catalog_lba+1)*SECTOR] = cat

    # ---- boot image (floppy) at LBA 21 ----
    iso[boot_image_lba*SECTOR:boot_image_lba*SECTOR+len(floppy)] = floppy

    # ---- root directory at LBA 20 ----
    rootlba = 20
    root = bytearray(SECTOR)
    rd = dir_record(b'\0', rootlba, SECTOR, 2, name_bytes=b'\0')
    rd1 = dir_record(b'\1', rootlba, SECTOR, 2, name_bytes=b'\1')
    root[0:len(rd)] = rd
    root[len(rd):len(rd)+len(rd1)] = rd1
    iso[root_lba*SECTOR:(root_lba+1)*SECTOR] = root

    # fix PVD root dir record extent (it was created before final layout)
    pvd[156:190] = dir_record(b'\0', rootlba, SECTOR, 2, name_bytes=b'\0')
    pvd[80:88] = both32(len(iso) // SECTOR)
    iso[16*SECTOR:17*SECTOR] = pvd
    # fix catalog load RBA is 21

    assert len(iso) % SECTOR == 0, len(iso)
    assert len(pvd) == SECTOR and len(brvd) == SECTOR and len(cat) == SECTOR
    open(out_path, 'wb').write(iso)
    print('mkiso: %s (%d bytes, %d sectors, catalog LBA %d, boot image at LBA %d)' % (
        out_path, len(iso), len(iso)//SECTOR, boot_catalog_lba, boot_image_lba))

if __name__ == '__main__':
    main()
