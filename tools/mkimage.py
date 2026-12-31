#!/usr/bin/env python3
"""Build the 1.44MB boot floppy image:

  LBA 0        boot sector (stage 1)
  LBA 1..8     stage 2 (8 sectors)
  LBA 9        kernel header: 'KRNL' + u32 sector count
  LBA 10..     kernel binary (padded to 512)
  LBA 10+N..   FAT12 filesystem region (as produced by mkfat12 + fs_region.bin)
"""
import os, sys, struct, subprocess

BUILD = sys.argv[1] if len(sys.argv) > 1 else 'build'

def read(p):
    return open(p, 'rb').read()

def main():
    boot1 = read(os.path.join(BUILD, 'boot1.bin'))
    boot2 = read(os.path.join(BUILD, 'boot2.bin'))
    kernel = read(os.path.join(BUILD, 'kernel.bin'))
    fs = read(os.path.join(BUILD, 'fs_region.bin'))
    assert len(boot1) == 512, len(boot1)
    assert len(boot2) == 4096, len(boot2)
    kpad = kernel + b'\0' * ((512 - len(kernel) % 512) % 512)
    ksecs = len(kpad) // 512
    header = b'KRNL' + struct.pack('<I', ksecs)
    total = 10 + ksecs + len(fs) // 512
    if total > 2880:
        raise SystemExit('image too big: %d sectors' % total)
    img = bytearray(2880 * 512)
    img[0:512] = boot1
    img[512:512 + len(boot2)] = boot2
    img[9*512:9*512+8] = header
    img[10*512:10*512+len(kpad)] = kpad
    off = (10 + ksecs) * 512
    img[off:off + len(fs)] = fs
    out = os.path.join(BUILD, 'os.img')
    open(out, 'wb').write(img)
    print('mkimage: %s (%d bytes) kernel=%d sectors (%d bytes), fs at LBA %d (%d sectors)' % (
        out, len(img), ksecs, len(kernel), 10 + ksecs, len(fs) // 512))

if __name__ == '__main__':
    main()
