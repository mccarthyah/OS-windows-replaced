#!/usr/bin/env python3
"""Build a FAT12 filesystem image from a host directory tree.

Usage: mkfat12.py <rootdir> <out.img> <total_sectors>
Layout: 1 reserved sector (BPB), 2 FATs, 224 root dir entries, 1 sector/cluster.
The kernel reads this image as a ramdisk (no BIOS disk access needed).
"""
import os, sys, struct

SECTOR = 512
DIRENT = 32

def short_name(name):
    base, dot, ext = name.rpartition('.') if '.' in name else (name, '', '')
    if not dot:
        base, ext = name, ''
    base = base.upper().replace(' ', '')[:8]
    ext = ext.upper()[:3]
    return (base.ljust(8) + ext.ljust(3)).encode('ascii')

class Fat12:
    def __init__(self, total_sectors):
        self.total = total_sectors
        self.reserved = 1
        self.fats = 2
        self.root_entries = 224
        self.root_sectors = (self.root_entries * DIRENT + SECTOR - 1) // SECTOR
        self.fat_sectors = 9
        self.data_start = self.reserved + self.fats * self.fat_sectors + self.root_sectors
        self.max_clusters = self.total - self.data_start
        self.img = bytearray(total_sectors * SECTOR)
        self.fat = [0xFF0] + [0xFFF] * 0  # cluster 0/1 reserved
        self.clusters = []  # cluster data list, index 2.. -> data
        self.next_cluster = 2

    def alloc_chain(self, data):
        n = max(1, (len(data) + SECTOR - 1) // SECTOR)
        first = self.next_cluster
        for i in range(n):
            self.next_cluster += 1
        return first, n

    def write_bpb(self, label=b'OSWIN      '):
        b = bytearray(SECTOR)
        b[0:3] = b'\xEB\x3C\x90'
        b[3:11] = b'OSWIN   '
        struct.pack_into('<HBHBHHBHHHII', b, 11,
            512, 1, 1, 2, self.root_entries, self.total if self.total < 65536 else 0, 0xF0,
            self.fat_sectors, 18, 2, 0, 0)
        struct.pack_into('<IHH', b, 36, 0, 0, 0x29)
        b[43:54] = label
        b[54:62] = b'FAT12   '
        b[510:512] = b'\x55\xAA'
        self.img[0:SECTOR] = b

    def add_file(self, data, start_cluster=None):
        n = len(data) // SECTOR + (1 if len(data) % SECTOR else 0)
        if n == 0: n = 1
        return n

    def sector_of_cluster(self, c):
        return self.data_start + (c - 2)

def build(root, out, total_sectors):
    fs = Fat12(total_sectors)
    # collect entries
    fat = {}  # cluster -> next cluster / 0xFFF

    def store(data):
        nonlocal fs
        n = (len(data) + SECTOR - 1) // SECTOR
        if n == 0: n = 1
        first = fs.next_cluster
        for i in range(n):
            c = first + i
            sec = fs.sector_of_cluster(c)
            if sec >= fs.total:
                raise SystemExit('FAT12 image full')
            chunk = data[i*SECTOR:(i+1)*SECTOR]
            fs.img[sec*SECTOR:sec*SECTOR+len(chunk)] = chunk
            fat[c] = (first + i + 1) if i < n - 1 else 0xFFF
        fs.next_cluster += n
        return first, len(data)

    entries = []  # (name11, attr, cluster, size)

    def add_tree(path, prefix, is_root):
        for name in sorted(os.listdir(path)):
            full = os.path.join(path, name)
            if os.path.isdir(full):
                # build subdirectory contents in memory
                sub = bytearray()
                sub_entries = []
                for cname in sorted(os.listdir(full)):
                    cfull = os.path.join(full, cname)
                    if os.path.isdir(cfull):
                        continue
                    data = open(cfull, 'rb').read()
                    cl, size = store(data)
                    sub_entries.append((short_name(cname), 0x20, cl, size))
                dirents = bytearray()
                dirents += b'.          ' + bytes([0x20]) + bytes(20) + struct.pack('<H', 0) + struct.pack('<I', 0)
                for e in sub_entries:
                    dirents += e[0] + bytes([e[1]]) + bytes(14) + struct.pack('<H', e[2]) + struct.pack('<I', e[3])
                cl, size = store(bytes(dirents))
                entries.append((short_name(name), 0x10, cl, size))
            else:
                data = open(full, 'rb').read()
                cl, size = store(data)
                entries.append((short_name(name), 0x20, cl, size))

    add_tree(root, b'', True)

    # root dir
    root_off = (fs.reserved + fs.fats * fs.fat_sectors) * SECTOR
    for i, (nm, attr, cl, size) in enumerate(entries):
        off = root_off + i * DIRENT
        fs.img[off:off+11] = nm
        fs.img[off+11] = attr
        struct.pack_into('<H', fs.img, off + 26, cl)
        struct.pack_into('<I', fs.img, off + 28, size)

    # FAT tables
    max_cluster = fs.next_cluster
    fat_bytes = bytearray(((max_cluster + 2) * 3 + 1) // 2 + 2)
    def set_fat(c, v):
        off = c * 3 // 2
        if c & 1:
            fat_bytes[off] = (fat_bytes[off] & 0x0F) | ((v << 4) & 0xF0)
            fat_bytes[off+1] = (v >> 4) & 0xFF
        else:
            fat_bytes[off] = v & 0xFF
            fat_bytes[off+1] = (fat_bytes[off+1] & 0xF0) | ((v >> 8) & 0x0F)
    fat_bytes[0:3] = bytes([0xF0, 0xFF, 0xFF])
    for c, v in fat.items():
        set_fat(c, v)
    for f in range(fs.fats):
        off = (fs.reserved + f * fs.fat_sectors) * SECTOR
        fs.img[off:off+len(fat_bytes)] = fat_bytes
        fs.img[off+510:off+512] = b'\x55\xAA'

    fs.write_bpb()
    open(out, 'wb').write(fs.img)
    print('wrote %s: %d sectors, %d files, %d clusters used' % (out, total_sectors, len(entries), fs.next_cluster - 2))

if __name__ == '__main__':
    build(sys.argv[1], sys.argv[2], int(sys.argv[3]))
