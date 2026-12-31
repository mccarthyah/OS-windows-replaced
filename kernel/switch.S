.code32
.section .text
.globl context_switch
/* void context_switch(u32 *old_esp, u32 new_esp) */
context_switch:
    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    movl 20(%esp), %eax
    movl %esp, (%eax)
    movl 24(%esp), %esp
    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    ret

.globl thread_entry_trampoline
.extern thread_exit
thread_entry_trampoline:
    sti
    popl %eax           /* entry function */
    popl %ebx           /* argument */
    pushl %ebx
    call *%eax
    call thread_exit
1:  hlt
    jmp 1b
