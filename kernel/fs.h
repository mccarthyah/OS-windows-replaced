#ifndef FS_H
#define FS_H
#include "types.h"

#define FS_MAX_FILES 128

struct fs_file {
    char name[64];          /* 8.3 name, normalized to uppercase no spaces: e.g. NOTEPAD EXE -> notepad.exe */
    char shortname[12];     /* raw 11-char FAT name */
    char dir[32];           /* directory it lives in ("" for root, "APPS" etc.) */
    u32 size;
    u32 first_cluster;
    u8  attr;
    u8  used;
    u8 *cache;              /* parsed contents (ramdisk is read-only) */
    u32 cache_size;
};

void fs_init(void);
int fs_open(const char *path, u8 **data, u32 *size);      /* cached copy */
int fs_read(const char *path, void *buf, u32 maxlen, u32 *outlen);
int fs_exists(const char *path);
int fs_list(char *out, int maxlen, const char *dir);
struct fs_file *fs_find(const char *name);
int fs_count(void);
struct fs_file *fs_entry(int i);
#endif
