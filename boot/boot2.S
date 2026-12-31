/* Stage 2 bootloader, loaded at physical 0x8000 by stage 1 (LBA 1..8).
 *
 *  1. collects an E820 memory map into bootinfo
 *  2. asks the VBE BIOS for a 32bpp linear-framebuffer mode
 *  3. loads the kernel (LBA 10..., 64K bounce buffer) to physical 0x100000
 *  4. enters protected mode and jumps to the kernel
 *
 * bootinfo struct at physical 0x600 (filled in here), 816 bytes.
 * It must NOT live at 0x8000: that is where stage 1 loads this file
 * (4 KB at 0x8000..0x8FFF), so filling bootinfo there overwrote the code of
 * do_e820 and friends while they were running.
 *   +0   u32 magic 'OWBO' (0x4F42574F)
 *   +4   u32 vbe_mode
 *   +8   u32 lfb_phys
 *   +12  u32 width
 *   +16  u32 height
 *   +20  u32 bpp
 *   +24  u32 pitch
 *   +28  u32 e820_count
 *   +32  32 entries * 24 bytes {u64 base, u64 len, u32 type, u32 pad}
 *   +800 u32 kernel_sectors
 *   +804 u32 kernel_entry (always 0x100000)
 */

.code16
.section .text
.globl _start

#define BOOTINFO 0x600       /* bootinfo: 816 B at 0x600..0x930, below the BDA-derived
                              * scratch area and clear of SeaBIOS's 0x7000 stack. */

_start:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    /* Stack: the conventional 0x7C00, growing down into free low memory
     * (0x7A00..0x7C00 is unused; boot1 at 0x7C00..0x7E00 is below the
     * kernel header read buffer at 0x7E00).  NOT 0x7000: SeaBIOS switches
     * to its own internal stack at physical 0x7000 (BUILD_STACK_ADDR) on
     * every BIOS call, which would destroy our frame mid-loop.  Also not
     * 0x8000 - that is stage 2 itself (loaded here, 4 KB). */
    movw $0x7C00, %sp
    sti
    /* Boot drive.  Stage 1 stored it at 0x500; %dl itself is not
     * guaranteed to survive the ljmp and stage 1's INT 10h print loop. */
    movb %dl, %al
    cmpb $0, 0x0500
    jz 1f
    movb 0x0500, %al
1:
    movb %al, (boot_drive)

    movl $0x4F42574F, BOOTINFO  /* 'OWBO' */

    movw $msg_s2, %si
    call print16

    call do_e820
    movw $msg_e820, %si
    call print16
    call do_vbe
    call load_kernel
    movw $msg_pm, %si
    call print16
    call do_reboot_to_pm
    hlt
    jmp .

print16:
    pushw %ax
    pushw %ds
    xorw %ax, %ax
    movw %ax, %ds
    pushw %bx
    pushw %si
1:
    lodsb                       /* DS:SI */
    testb %al, %al
    jz 2f
    movb $0x0E, %ah
    movw $0x0007, %bx
    int $0x10
    jmp 1b
2:
    popw %si
    popw %bx
    popw %ds
    popw %ax
    ret

/* ------------------------------------------------------------------ */
/* E820 memory map                                                    */
do_e820:
    xorw %ax, %ax
    movw %ax, %ds
    movl $0, BOOTINFO+28
    xorl %ebx, %ebx
.e820_loop:
    xorw %ax, %ax
    movw %ax, %es               /* ES:DI = destination entry */
    movl BOOTINFO+28, %eax
    imull $24, %eax
    addw $BOOTINFO+32, %ax
    movw %ax, %di
    movl $0xE820, %eax
    movl $24, %ecx
    movl $0x534D4150, %edx
    int $0x15
    jc .e820_done
    cmpl $0x534D4150, %eax
    jne .e820_done
    incl BOOTINFO+28
    cmpl $32, BOOTINFO+28
    jae .e820_done
    testl %ebx, %ebx
    jnz .e820_loop
.e820_done:
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    ret

/* ------------------------------------------------------------------ */
/* VBE mode selection                                                 */
/* mode info block at 0x9200, mode list at 0x9000 (BIOS fills 0x9000) */
mode_list:
    /* 32bpp linear-framebuffer modes.  The 0x1xx numbers are NOT 32bpp on
     * the Bochs/QEMU stdvga VBE (0x115 = 800x600x24, 0x114 = 800x600x16,
     * 0x112 = 640x480x24, 0x118 = 1024x768x24, 0x101 = 640x480x8) - the
     * 32bpp modes are the 0x14x group. */
    .word 0x144   /* 1024x768 32bpp */
    .word 0x143   /* 800x600  32bpp */
    .word 0x142   /* 640x480  32bpp */
    .word 0x14c   /* 1152x864 32bpp */
    .word 0x145   /* 1280x1024 32bpp */
    .word 0xFFFF

do_vbe:
    xorw %ax, %ax
    movw %ax, %ds
    /* get controller info (we only need the BIOS to be happy) */
    xorw %ax, %ax
    movw %ax, %es
    movw $0x9000, %di
    movl $0x56424532, 0x9000    /* "VBE2" request */
    movw $0x4F00, %ax
    xorw %bx, %bx
    int $0x10
    movw $mode_list, %si
.next_mode:
    movw (%si), %cx
    addw $2, %si
    cmpw $0xFFFF, %cx
    je .no_mode
    pushw %cx
    pushw %si                   /* INT 10h is not required to preserve SI */
    xorw %ax, %ax
    movw %ax, %es
    movw $0x9200, %di
    movw $0x4F01, %ax
    int $0x10
    popw %si
    popw %cx
    cmpw $0x004F, %ax
    jne .next_mode
    movb 0x9200+25, %al         /* bpp */
    cmpb $32, %al
    jne .next_mode
    movw 0x9200+0, %ax          /* mode attributes (VBE 2.0 reports 0xBB) */
    testw $0x0090, %ax          /* bit7 = LFB available, bit4 = graphics */
    jz .next_mode
    testw $0x0001, %ax          /* bit0 = mode supported */
    jz .next_mode
    /* try to set it */
    pushw %cx
    xorw %ax, %ax
    movw %ax, %es
    movw $0x4F02, %ax
    movw %cx, %bx
    orw  $0x4000, %bx
    int $0x10
    popw %cx
    cmpw $0x004F, %ax
    jne .next_mode
    movw %cx, BOOTINFO+4
    movzwl 0x9200+16, %eax      /* BytesPerScanLine (offset 0x10) */
    movl %eax, BOOTINFO+24
    movzwl 0x9200+18, %eax      /* XResolution (offset 0x12) */
    movl %eax, BOOTINFO+12
    movzwl 0x9200+20, %eax      /* YResolution (offset 0x14) */
    movl %eax, BOOTINFO+16
    movzbl 0x9200+25, %eax      /* bpp */
    movl %eax, BOOTINFO+20
    movl 0x9200+40, %eax        /* phys base */
    movl %eax, BOOTINFO+8
    movw $msg_vbe, %si
    call print16
    ret
.no_mode:
    movl $0, BOOTINFO+4
    movl $0, BOOTINFO+8
    movl $640, BOOTINFO+12
    movl $480, BOOTINFO+16
    movl $32, BOOTINFO+20
    movl $2560, BOOTINFO+24
    movw $msg_novbe, %si
    call print16
    ret


/* ------------------------------------------------------------------ */
/* copy_chunk: move 0x5002 sectors from 0x10000 to copy_dst            */
/* using the BIOS extended-memory block move (INT 15h / AH=87h).      */
/* The bounce buffer at 0x10000 is below 1MB, so it is addressable    */
/* with a plain 16-bit descriptor; the destination may be >= 1MB.     */
/*                                                                     */
/* GDT layout at copy_gdt (see the table below):                      */
/*   +0  null        +8  BIOS GDT    +16 source   +24 dest            */
/*   +32 BIOS CS     +40 BIOS SS                                       */
/* ------------------------------------------------------------------ */
copy_chunk:
    xorw %ax, %ax
    movw %ax, %ds
    pushw %es
    pushw %si
    pushw %bx
    pushw %cx
    /* fill the destination descriptor's base = copy_dst */
    movl copy_dst, %eax
    movw %ax, copy_gdt+24+2     /* base_low  (descriptor byte 2..3) */
    shrl $16, %eax
    movb %al, copy_gdt+24+4     /* base_mid  (descriptor byte 4)    */
    movb %ah, copy_gdt+24+7     /* base_high (descriptor byte 7)    */
    /* ES:SI -> descriptor table (ES must be 0) */
    xorw %ax, %ax
    movw %ax, %es
    movw $copy_gdt, %si
    /* CX = number of words = sectors * 256 */
    movw 0x5002, %cx
    shlw $8, %cx
    movb $0x87, %ah
    int $0x15
    pushfw
    xorw %ax, %ax               /* the BIOS handler may leave DS != 0 */
    movw %ax, %ds
    movw %ax, %es
    popfw
    jc .copy_fail
    popw %cx
    popw %bx
    popw %si
    popw %es
    ret
.copy_fail:
    movw $msg_kfail, %si
    call print16
    hlt
    jmp .

.align 4
copy_gdt:
    .quad 0x0000000000000000    /* +0  null */
    .quad 0x0000000000000000    /* +8  GDT (filled in by the BIOS) */
    /* +16 source: base 0x00010000, limit 0xFFFF, byte granular, data RW */
    .quad 0x000093010000FFFF
    /* +24 dest: base patched at run time, limit 0xFFFF, data RW */
    .quad 0x000093000000FFFF
    .quad 0x0000000000000000    /* +32 CS (filled in by the BIOS) */
    .quad 0x0000000000000000    /* +40 SS (filled in by the BIOS) */


/* ------------------------------------------------------------------ */
/* read_sectors: read %ax sectors from LBA in cur_lba into 0x1000:0000  */
/* using OLD-STYLE INT 13h AH=02h (CHS).                                */
/*                                                                      */
/* CHS is required, not a nicety: SeaBIOS's handle_13() for the El      */
/* Torito floppy-emulated drive refuses anything above ah=0x16          */
/* ("Only old-style commands supported" -> disk_13XX -> CF=1), so an    */
/* AH=0x42 extended read fails outright on a CD-ROM boot.               */
/*                                                                      */
/* Geometry of the 1.44MB floppy emulation: 80 cylinders, 2 heads,      */
/* 18 sectors/track (cdrom.c sets cdemu media 2 -> 18 spt).  The read   */
/* is clamped to the end of the current track so a single call never    */
/* crosses one.                                                         */
/*                                                                      */
/* In:  %ax = sectors to read (1..64)                                   */
/* Out: %ax = sectors actually read, 0x5002 = same, CF set on failure   */
/* Clobbers: ax, bx, cx, dx, si                                         */
/* ------------------------------------------------------------------ */
read_sectors:
    xorw %dx, %dx
    movw %dx, %ds
    movw %dx, %es
    pushw %ax                   /* requested count */
    movl cur_lba, %eax
    xorl %edx, %edx
    movl $18, %ebx
    divl %ebx                   /* eax = track, edx = sector-in-track */
    movw %dx, %si               /* 0-based sector within the track */
    xorl %edx, %edx
    movl $2, %ebx
    divl %ebx                   /* eax = cylinder, edx = head */
    movl %eax, %ebx             /* cylinder */
    popw %ax                    /* requested count */
    /* clamp the count to the sectors left in this track */
    pushw %si
    movw $18, %cx
    subw %si, %cx               /* sectors remaining in this track */
    cmpw %cx, %ax
    jbe 1f
    movw %cx, %ax
1:
    popw %si
    movw %ax, 0x5002            /* final count */
    /* CX = cyl<<8 | sector(1-based); with cyl < 256 the high 2 bits are 0 */
    movw %bx, %cx
    shlw $8, %cx
    movw %si, %bx
    incw %bx
    orw %bx, %cx
    /* DH = head (0/1) */
    movw %dx, %bx
    movb %bl, %dh
    /* ES:BX = 0x1000:0000 bounce buffer */
    movw $0x1000, %bx
    movw %bx, %es
    xorw %bx, %bx
    movb (boot_drive), %dl
    movb $0x02, %ah
    int $0x13
    pushfw
    xorw %ax, %ax               /* a BIOS handler may leave DS != 0 */
    movw %ax, %ds
    movw %ax, %es
    popfw
    jc .rs_fail
    movw 0x5002, %ax
    clc
    ret
.rs_fail:
    stc
    ret

/* ------------------------------------------------------------------ */
/* Kernel load: sector 9 holds {u32 'KRNL', u32 sector_count}         */
/* Sectors are read into a 32KB bounce buffer at 0x10000 with CHS      */
/* INT 13h, then moved to 0x100000 by the INT 15h/AH=87h block move.   */
load_kernel:
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    /* read kernel header (sector 9) with a CHS read */
    movl $9, cur_lba
    movw $1, %ax
    call read_sectors
    jc .fail
    /* the read landed in the 0x1000:0000 bounce buffer: copy the header
     * sector up to 0x7E00 where the rest of the code expects it */
    pushw %es
    pushw %ds
    movw $0x1000, %ax
    movw %ax, %ds
    xorw %si, %si
    xorw %ax, %ax
    movw %ax, %es
    movw $0x7E00, %di
    movw $256, %cx
    cld
    rep movsw
    popw %ds
    popw %es
    cmpl $0x4C4E524B, 0x7E00    /* 'KRNL' */
    jne .fail
    movl 0x7E04, %eax
    movl %eax, BOOTINFO+800       /* kernel_sectors */
    movl $0x100000, BOOTINFO+804  /* kernel_entry */

    movl %eax, sectors_left
    movl $10, cur_lba
    movl $0x100000, copy_dst

.chunk:
    movl sectors_left, %eax
    testl %eax, %eax
    jz .done
    cmpl $64, %eax
    jbe 1f
    movl $64, %eax
1:
    call read_sectors           /* CHS read into 0x1000:0000; 0x5002 = count */
    jc .fail

    /* copy dap_count*512 bytes from 0x1000:0000 to copy_dst.
     * copy_dst is >= 1MB, which a real-mode ES:DI copy cannot reach (the
     * 16-bit segment base wraps: 0x100000 >> 4 = 0x10000 -> 0), so use the
     * BIOS extended-memory block move INT 15h/AH=87h. */
    call copy_chunk
    movzwl 0x5002, %eax
    movl %eax, %ebx
    shll $9, %ebx
    addl %ebx, copy_dst
    addl %eax, cur_lba
    subl %eax, sectors_left
    jmp .chunk
.done:
    movw $msg_kload, %si
    call print16

    /* ---- load the FAT12 filesystem as a ramdisk at 0x800000 ---- */
    /* Layout of the floppy image: LBA 0 boot sector, 1..8 stage2,   */
    /* LBA 9 kernel header, 10..10+N kernel, then the FAT12 region   */
    /* exactly as the image builder laid it out (byte offset         */
    /* 10*512 + N*512, i.e. LBA 10+N). We copy the whole remainder   */
    /* of the image (up to 2880 sectors total -> 1.44MB) to 0x800000 */
    /* so the kernel can read files without a disk driver.           */
    movl BOOTINFO+800, %eax       /* kernel_sectors */
    addl $10, %eax              /* starting LBA of the fs area */
    movl %eax, cur_lba
    movl $2880, %ebx
    subl %eax, %ebx
    movl %ebx, sectors_left     /* sectors remaining in the image */
    movl $0x800000, copy_dst

.rd_chunk:
    movl sectors_left, %eax
    testl %eax, %eax
    jz .rd_done
    cmpl $64, %eax
    jbe 1f
    movl $64, %eax
1:
    call read_sectors           /* CHS read into 0x1000:0000; 0x5002 = count */
    jc .rd_fail
    call copy_chunk
    movzwl 0x5002, %eax
    movl %eax, %ebx
    shll $9, %ebx
    addl %ebx, copy_dst
    addl %eax, cur_lba
    subl %eax, sectors_left
    jmp .rd_chunk
.rd_done:
    movl $0x800000, BOOTINFO+808  /* ramdisk base */
    movl BOOTINFO+800, %ecx
    addl $10, %ecx
    movl $2880, %eax
    subl %ecx, %eax
    shll $9, %eax
    movl %eax, BOOTINFO+812       /* ramdisk bytes */
    movw $msg_rd, %si
    call print16
    ret
.rd_fail:
    movl $0, BOOTINFO+808
    movl $0, BOOTINFO+812
    movw $msg_rdfail, %si
    call print16
    ret
.fail:
    movw $msg_kfail, %si
    call print16
    hlt
    jmp .

/* ------------------------------------------------------------------ */
do_reboot_to_pm:
    xorw %ax, %ax
    movw %ax, %ds
    cli
    lgdt gdt_desc
    movl %cr0, %eax
    orl $1, %eax
    movl %eax, %cr0
    ljmp $0x08, $pm_entry

.code32
pm_entry:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movl $0x90000, %esp
    movl $BOOTINFO, %ebx        /* bootinfo pointer in EBX */
    movl $0x100000, %eax        /* kernel entry (load the immediate!) */
    jmp *%eax

gdt:
    .quad 0
    .quad 0x00CF9A000000FFFF
    .quad 0x00CF92000000FFFF
gdt_end:
gdt_desc:
    .word gdt_end - gdt - 1
    .long gdt

boot_drive:   .byte 0
cur_lba:      .long 10
sectors_left: .long 0
copy_dst:     .long 0x100000

msg_s2:    .asciz "Stage2: memory + video\r\n"
msg_e820:  .asciz "Stage2: e820 done\r\n"
msg_pm:    .asciz "Stage2: entering protected mode\r\n"
msg_vbe:   .asciz "Stage2: VBE framebuffer OK\r\n"
msg_novbe: .asciz "Stage2: no VBE mode\r\n"
msg_kload: .asciz "Stage2: kernel loaded\r\n"
msg_kfail: .asciz "Stage2: KERNEL LOAD FAILED\r\n"
msg_rd:    .asciz "Stage2: ramdisk loaded\r\n"
msg_rdfail:.asciz "Stage2: ramdisk load failed\r\n"

.org 4096
