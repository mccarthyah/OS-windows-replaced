#ifndef TYPES_H
#define TYPES_H
typedef unsigned char  u8;
typedef signed char    s8;
typedef unsigned short u16;
typedef signed short   s16;
typedef unsigned int   u32;
typedef signed int     s32;
typedef unsigned long long u64;
typedef signed long long   s64;
typedef u32 size_t;
typedef u32 uintptr_t;
#define NULL ((void*)0)
#define TRUE 1
#define FALSE 0

/* Bootinfo handed over by stage2 at physical 0x600 (EBX points at it) */
struct e820_entry { u64 base; u64 len; u32 type; u32 pad; };
struct bootinfo {
    u32 magic;
    u32 vbe_mode;
    u32 lfb_phys;
    u32 width;
    u32 height;
    u32 bpp;
    u32 pitch;
    u32 e820_count;
    struct e820_entry e820[32];
    u32 kernel_sectors;
    u32 kernel_entry;
} __attribute__((packed));

static inline void outb(u16 port, u8 val){ __asm__ volatile("outb %0,%1"::"a"(val),"Nd"(port)); }
static inline u8 inb(u16 port){ u8 r; __asm__ volatile("inb %1,%0":"=a"(r):"Nd"(port)); return r; }
static inline void outw(u16 port, u16 val){ __asm__ volatile("outw %0,%1"::"a"(val),"Nd"(port)); }
static inline u16 inw(u16 port){ u16 r; __asm__ volatile("inw %1,%0":"=a"(r):"Nd"(port)); return r; }
static inline void outl(u16 port, u32 val){ __asm__ volatile("outl %0,%1"::"a"(val),"Nd"(port)); }
static inline u32 inl(u16 port){ u32 r; __asm__ volatile("inl %1,%0":"=a"(r):"Nd"(port)); return r; }
static inline void cli(void){ __asm__ volatile("cli"); }
static inline void sti(void){ __asm__ volatile("sti"); }
static inline void hlt(void){ __asm__ volatile("hlt"); }
static inline u32 irq_save(void){ u32 f; __asm__ volatile("pushf; pop %0; cli":"=r"(f)::"memory"); return f; }
static inline void irq_restore(u32 f){ __asm__ volatile("push %0; popf"::"r"(f):"memory","cc"); }
#endif
