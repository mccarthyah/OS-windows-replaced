/* Stage 2 bootloader, loaded at physical 0x8000 by stage 1 (LBA 1..8).
 *
 *  1. collects an E820 memory map into bootinfo
 *  2. asks the VBE BIOS for a 32bpp linear-framebuffer mode
 *  3. loads the kernel (LBA 10..., 64K bounce buffer) to physical 0x100000
 *  4. enters protected mode and jumps to the kernel
 *
 * bootinfo struct at physical 0x8000 (filled in here):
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
_start:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw $0x8000, %sp
    sti
    movb %dl, (boot_drive)

    movl $0x4F42574F, 0x8000    /* 'OWBO' */

    movw $msg_s2, %si
    call print16

    call do_e820
    call do_vbe
    call load_kernel
    call do_reboot_to_pm
    hlt
    jmp .

print16:
    pushw %ax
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
    popw %ax
    ret

/* ------------------------------------------------------------------ */
/* E820 memory map                                                    */
do_e820:
    movl $0, 0x8000+28
    movw $0x8000+32, %di
    xorl %ebx, %ebx
.e820_loop:
    movl $0xE820, %eax
    movl $24, %ecx
    movl $0x534D4150, %edx
    int $0x15
    jc .e820_done
    cmpl $0x534D4150, %eax
    jne .e820_done
    incl 0x8000+28
    addw $24, %di
    cmpl $32, 0x8000+28
    jae .e820_done
    testl %ebx, %ebx
    jnz .e820_loop
.e820_done:
    ret

/* ------------------------------------------------------------------ */
/* VBE mode selection                                                 */
/* mode info block at 0x9200, mode list at 0x9000 (BIOS fills 0x9000) */
mode_list:
    .word 0x115   /* 1024x768 32bpp */
    .word 0x114   /* 800x600  32bpp */
    .word 0x112   /* 640x480  32bpp */
    .word 0x118   /* 1024x768 24bpp */
    .word 0x101   /* 640x480  8bpp  */
    .word 0xFFFF

do_vbe:
    /* get controller info (we only need the BIOS to be happy) */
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
    movw $0x9200, %di
    movw $0x4F01, %ax
    int $0x10
    popw %cx
    cmpw $0x004F, %ax
    jne .next_mode
    movb 0x9200+25, %al         /* bpp */
    cmpb $32, %al
    jne .next_mode
    movb 0x9200+0, %al          /* mode attributes */
    testb $0x90, %al            /* graphics + linear framebuffer */
    cmpb $0x90, %al
    jne .next_mode
    /* try to set it */
    pushw %cx
    movw $0x4F02, %ax
    movw %cx, %bx
    orw  $0x4000, %bx
    int $0x10
    popw %cx
    cmpw $0x004F, %ax
    jne .next_mode
    movw %cx, 0x8000+4
    movl 0x9200+18, %eax        /* pitch */
    movl %eax, 0x8000+24
    movzwl 0x9200+20, %eax      /* width */
    movl %eax, 0x8000+12
    movzwl 0x9200+22, %eax      /* height */
    movl %eax, 0x8000+16
    movzbl 0x9200+25, %eax      /* bpp */
    movl %eax, 0x8000+20
    movl 0x9200+40, %eax        /* phys base */
    movl %eax, 0x8000+8
    movw $msg_vbe, %si
    call print16
    ret
.no_mode:
    movl $0, 0x8000+4
    movl $0, 0x8000+8
    movl $640, 0x8000+12
    movl $480, 0x8000+16
    movl $32, 0x8000+20
    movl $2560, 0x8000+24
    movw $msg_novbe, %si
    call print16
    ret

/* ------------------------------------------------------------------ */
/* Kernel load: sector 9 holds {u32 'KRNL', u32 sector_count}         */
/* We read via BIOS extended read into a 32KB bounce buffer at        */
/* 0x10000 and copy (in chunks of <=64KB) to 0x100000 with ES:DI.     */
load_kernel:
    /* read kernel header (sector 9) */
    movb $16, 0x5000
    movb $0, 0x5001
    movw $1, 0x5002
    movw $0x7E00, 0x5004
    movw $0, 0x5006
    movl $9, 0x5008
    movl $0, 0x500C
    movw $0x5000, %si
    movb $0x42, %ah
    movb (boot_drive), %dl
    int $0x13
    jc .fail
    cmpl $0x4C4E524B, 0x7E00    /* 'KRNL' */
    jne .fail
    movl 0x7E04, %eax
    movl %eax, 0x8000+800       /* kernel_sectors */
    movl $0x100000, 0x8000+804  /* kernel_entry */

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
    movw %ax, 0x5002            /* dap_count */
    movw $0x1000, 0x5006        /* dap_seg */
    movw $0, 0x5004             /* dap_off */
    movl cur_lba, %ebx
    movl %ebx, 0x5008
    movl $0, 0x500C
    movw $0x5000, %si
    movb $0x42, %ah
    movb (boot_drive), %dl
    int $0x13
    jc .fail

    /* copy dap_count*512 bytes from 0x1000:0000 to copy_dst */
    movl copy_dst, %eax
    movw %ax, %di
    andw $0x000F, %di
    shrl $4, %eax
    movw %ax, %es
    movw $0x1000, %ax
    movw %ax, %ds
    xorw %si, %si
    movw 0x5002, %cx
    shlw $8, %cx
    cld
    rep movsw
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movzwl 0x5002, %eax
    shll $9, %eax
    addl %eax, copy_dst
    movl cur_lba, %ebx
    movzwl 0x5002, %eax
    addl %eax, %ebx
    movl %ebx, cur_lba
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
    movl 0x8000+800, %eax       /* kernel_sectors */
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
    movw %ax, 0x5002
    movw $0x1000, 0x5006
    movw $0, 0x5004
    movl cur_lba, %ebx
    movl %ebx, 0x5008
    movl $0, 0x500C
    movw $0x5000, %si
    movb $0x42, %ah
    movb (boot_drive), %dl
    int $0x13
    jc .rd_fail
    movl copy_dst, %eax
    movw %ax, %di
    andw $0x000F, %di
    shrl $4, %eax
    movw %ax, %es
    movw $0x1000, %ax
    movw %ax, %ds
    xorw %si, %si
    movw 0x5002, %cx
    shlw $8, %cx
    cld
    rep movsw
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movzwl 0x5002, %eax
    shll $9, %eax
    addl %eax, copy_dst
    movl cur_lba, %ebx
    movzwl 0x5002, %eax
    addl %eax, %ebx
    movl %ebx, cur_lba
    movzwl 0x5002, %eax
    subl %eax, sectors_left
    jmp .rd_chunk
.rd_done:
    movl $0x800000, 0x8000+808  /* ramdisk base */
    movl 0x8000+800, %ecx
    addl $10, %ecx
    movl $2880, %eax
    subl %ecx, %eax
    shll $9, %eax
    movl %eax, 0x8000+812       /* ramdisk bytes */
    movw $msg_rd, %si
    call print16
    ret
.rd_fail:
    movl $0, 0x8000+808
    movl $0, 0x8000+812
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
    movl $0x8000, %ebx          /* bootinfo pointer in EBX */
    movl 0x100000, %eax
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
msg_vbe:   .asciz "Stage2: VBE framebuffer OK\r\n"
msg_novbe: .asciz "Stage2: no VBE mode\r\n"
msg_kload: .asciz "Stage2: kernel loaded\r\n"
msg_kfail: .asciz "Stage2: KERNEL LOAD FAILED\r\n"
msg_rd:    .asciz "Stage2: ramdisk loaded\r\n"
msg_rdfail:.asciz "Stage2: ramdisk load failed\r\n"

.org 4096
