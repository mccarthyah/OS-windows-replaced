#include "types.h"
#include "fs.h"
#include "serial.h"

extern void *heap_alloc(size_t size);
extern void *memcpy(void *d, const void *s, size_t n);
extern char *strncpy(char *d, const char *s, size_t n);

struct bpb {
    u16 bytes_per_sector;
    u8  sectors_per_cluster;
    u16 reserved;
    u8  fats;
    u16 root_entries;
    u16 total_sectors16;
    u8  media;
    u16 fat_sectors;
} __attribute__((packed));

static u8 *rd_base = 0;
static u32 rd_bytes = 0;
static u16 bps = 512, root_entries = 224, fat_sectors = 9;
static u8  spc = 1, nfats = 2;
static u16 reserved = 1;
static u32 fat_lba = 1, root_lba = 0, data_lba = 0;
static u32 total_sectors = 2880;
static struct fs_file files[FS_MAX_FILES];
static int nfiles = 0;

static u8 *rd_ptr(u32 off) { return rd_base + off; }

static u32 cluster_off(u32 cluster)
{
    return (data_lba + (cluster - 2)) * bps;
}

static u32 fat_next(u32 cluster)
{
    u32 off = fat_lba * bps + cluster * 3 / 2;
    u32 v;
    if (cluster & 1) v = (rd_ptr(off)[0] >> 4) | ((u32)rd_ptr(off)[1] << 4);
    else v = rd_ptr(off)[0] | ((rd_ptr(off)[1] & 0x0F) << 8);
    v &= 0xFFF;
    if (v >= 0xFF8) return 0xFFFFFFFF;  /* end of chain */
    if (v == 0xFF7) return 0xFFFFFFFF;  /* bad cluster */
    return v;
}

static int name_eq(const char *a, const char *b)
{
    while (*a && *b) {
        char ca = *a, cb = *b;
        if (ca >= 'a' && ca <= 'z') ca -= 32;
        if (cb >= 'a' && cb <= 'z') cb -= 32;
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == 0 && *b == 0;
}

/* convert 8.3 raw name into "name.ext" (lowercase, no padding) */
static void normalize(const u8 *raw, char *out)
{
    int o = 0;
    int n = 8;
    while (n > 0 && raw[n-1] == ' ') n--;
    for (int i = 0; i < n; i++) {
        char c = raw[i];
        if (c >= 'A' && c <= 'Z') c += 32;
        out[o++] = c;
    }
    int e = 3;
    while (e > 0 && raw[8+e-1] == ' ') e--;
    if (e > 0) {
        out[o++] = '.';
        for (int i = 0; i < e; i++) {
            char c = raw[8+i];
            if (c >= 'A' && c <= 'Z') c += 32;
            out[o++] = c;
        }
    }
    out[o] = 0;
}

static void scan_dir(u32 lba, u32 nsec, const char *dirname)
{
    for (u32 s = 0; s < nsec; s++) {
        u8 *d = rd_ptr((lba + s) * bps);
        for (u32 i = 0; i < bps / 32; i++) {
            u8 *e = d + i * 32;
            if (e[0] == 0) return;
            if (e[0] == 0xE5) continue;
            u8 attr = e[11];
            if (attr & 0x0F) continue;          /* LFN entry */
            if (e[0] == '.') continue;
            if (nfiles >= FS_MAX_FILES) return;
            struct fs_file *f = &files[nfiles];
            for (int k = 0; k < 11; k++) f->shortname[k] = e[k];
            f->shortname[11] = 0;
            normalize(e, f->name);
            f->size = *(u32*)(e + 28);
            f->first_cluster = *(u16*)(e + 26);
            f->attr = attr;
            f->used = 1;
            f->cache = 0;
            f->cache_size = 0;
            strncpy(f->dir, dirname, sizeof(f->dir)-1);
            f->dir[sizeof(f->dir)-1] = 0;
            nfiles++;
        }
    }
}

void fs_init(void)
{
    extern struct bootinfo *g_bootinfo;
    struct bootinfo *bi = g_bootinfo;
    rd_base = (u8*)0x800000;   /* ramdisk is always loaded at 8MB by stage 2 */
    rd_bytes = 2880 * 512;
    if (bi->magic == 0x4F42574F) {
        u32 rb = *(u32*)((u8*)bi + 808);
        u32 rs = *(u32*)((u8*)bi + 812);
        if (rb) { rd_base = (u8*)rb; if (rs) rd_bytes = rs; }
    }
    serial_printf("[fs] ramdisk at %x size %d\n", (u32)rd_base, rd_bytes);
    u8 *b = rd_ptr(0);
    bps = *(u16*)(b + 11);
    spc = b[13];
    reserved = *(u16*)(b + 14);
    nfats = b[16];
    root_entries = *(u16*)(b + 17);
    total_sectors = *(u16*)(b + 19);
    fat_sectors = *(u16*)(b + 22);
    if (bps != 512) { serial_puts("[fs] unsupported sector size\n"); return; }
    fat_lba = reserved;
    root_lba = reserved + nfats * fat_sectors;
    u32 root_sectors = (root_entries * 32 + bps - 1) / bps;
    data_lba = root_lba + root_sectors;

    nfiles = 0;
    scan_dir(root_lba, root_sectors, "");
    /* also scan one level of subdirectories (e.g. APPS) */
    int top = nfiles;
    for (int i = 0; i < top; i++) {
        if (files[i].attr & 0x10) {
            u32 c = files[i].first_cluster;
            u32 lba = data_lba + (c - 2);
            char dn[32];
            strncpy(dn, files[i].name, 31); dn[31] = 0;
            scan_dir(lba, 1, dn);
        }
    }
    serial_printf("[fs] %d files on volume\n", nfiles);
}

struct fs_file *fs_find(const char *name)
{
    for (int i = 0; i < nfiles; i++)
        if (files[i].used && name_eq(files[i].name, name)) return &files[i];
    return 0;
}

int fs_count(void) { return nfiles; }
struct fs_file *fs_entry(int i) { return (i >= 0 && i < nfiles) ? &files[i] : 0; }

int fs_exists(const char *path)
{
    const char *p = path;
    if (*p == '/') p++;
    const char *last = p;
    for (const char *q = p; *q; q++) if (*q == '/') last = q + 1;
    struct fs_file *f = fs_find(last);
    if (!f) return 0;
    return 1;
}

/* The ramdisk is read-only, so each file's contents are parsed once and the
 * resulting heap buffer is kept.  fs_open used to allocate a fresh copy on
 * every call: the bump allocator never frees, so each app launch leaked the
 * whole executable (winmine.exe is 117 KB; ~30 launches exhausted the 3.8 MB
 * kernel heap and the next launch failed silently). */
int fs_open(const char *path, u8 **data, u32 *size)
{
    const char *p = path;
    if (*p == '/') p++;
    const char *last = p;
    for (const char *q = p; *q; q++) if (*q == '/') last = q + 1;
    struct fs_file *f = fs_find(last);
    if (!f) return 0;
    if (f->cache && f->cache_size == f->size) {
        *data = f->cache;
        if (size) *size = f->size;
        return 1;
    }
    u8 *buf = (u8*)heap_alloc(f->size + 16);
    if (!buf) return 0;
    u32 got = 0;
    u32 c = f->first_cluster;
    while (c >= 2 && c < 0xFF8 && got < f->size) {
        u32 off = cluster_off(c);
        u32 chunk = bps * spc;
        if (got + chunk > f->size) chunk = f->size - got;
        if (off + chunk > rd_bytes) break;
        memcpy(buf + got, rd_base + off, chunk);
        got += chunk;
        c = fat_next(c);
    }
    if (got > 0) { f->cache = buf; f->cache_size = got; }
    *data = buf;
    if (size) *size = got;
    return got == f->size ? 1 : (got > 0);
}

int fs_read(const char *path, void *buf, u32 maxlen, u32 *outlen)
{
    u8 *data; u32 size;
    if (!fs_open(path, &data, &size)) { if (outlen) *outlen = 0; return 0; }
    u32 n = size < maxlen ? size : maxlen;
    memcpy(buf, data, n);
    if (outlen) *outlen = n;
    return 1;
}

int fs_list(char *out, int maxlen, const char *dir)
{
    int o = 0;
    for (int i = 0; i < nfiles; i++) {
        if (!files[i].used) continue;
        if (files[i].attr & 0x10) continue;
        if (dir && *dir && !name_eq(files[i].dir, dir)) continue;
        int n = 0;
        while (files[i].name[n] && o < maxlen - 2) out[o++] = files[i].name[n++];
        out[o++] = '\n';
    }
    if (o < maxlen) out[o] = 0;
    return o;
}
