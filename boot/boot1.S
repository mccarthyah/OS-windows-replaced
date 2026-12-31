/* Stage 1 boot sector: loaded by the BIOS at 0000:7C00 from a 1.44MB floppy
 * (real floppy, or the El Torito 1.44MB floppy-emulation image in the ISO).
 * Loads stage 2 (8 sectors, LBA 1..8) to 0800:0000 and jumps to it.
 */
.code16
.section .text
.globl _start
_start:
    jmp real_start
    nop

real_start:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw $0x7C00, %sp
    sti
    movb %dl, (0x0500)          /* remember boot drive */
    movw $msg_boot, %si
    call print

    /* read stage 2: 8 sectors starting at LBA 1 (cyl 0, head 0, sector 2) */
    movw $3, %bp                /* retry counter */
retry:
    movw $0x0800, %ax
    movw %ax, %es
    movw $0x0000, %bx
    movb $0x00, %ch             /* cylinder 0 */
    movb $0x00, %dh             /* head 0 */
    movb $0x02, %cl             /* sector 2 */
    movb $8, %al                /* 8 sectors */
    movb (0x0500), %dl
    movb $0x02, %ah
    int  $0x13
    jnc  loaded
    /* reset disk and retry */
    movb (0x0500), %dl
    xorw %ax, %ax
    int  $0x13
    decw %bp
    jnz  retry
    movw $msg_err, %si
    call print
    hlt
    jmp .

loaded:
    movw $msg_ok, %si
    call print
    ljmp $0x0800, $0x0000

/* print NUL-terminated string at %si via BIOS teletype */
print:
    pushw %ax
    pushw %bx
loop:
    lodsb
    testb %al, %al
    jz   1f
    movb $0x0E, %ah
    movw $0x0007, %bx
    int  $0x10
    jmp  loop
1:
    popw %bx
    popw %ax
    ret

msg_boot: .asciz "Booting OS-windows-replaced...\r\n"
msg_ok:   .asciz "Stage2 loaded.\r\n"
msg_err:  .asciz "Disk read error!\r\n"

.org 510
.word 0xAA55
