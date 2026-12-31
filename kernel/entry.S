/* Kernel entry: stage 2 jumps here in 32-bit protected mode with
 * EBX = bootinfo pointer (0x8000).  We set up a flat GDT (already
 * installed by stage 2), a kernel stack, clear BSS and call kmain. */
.code32
.section .text.entry
.globl _start
_start:
    cli
    movl %ebx, %esi             /* bootinfo */
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movl $kstack_top, %esp

    /* clear BSS */
    movl $__bss_start, %edi
    movl $__bss_end, %ecx
    subl %edi, %ecx
    xorl %eax, %eax
    cld
    rep stosb

    pushl %esi                  /* bootinfo */
    call kmain
    cli
1:  hlt
    jmp 1b

.section .bss
.align 16
kstack_bottom:
    .skip 65536
kstack_top:
