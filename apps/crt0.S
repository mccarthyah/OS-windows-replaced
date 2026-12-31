/* Application startup stub.  The PE loader jumps here with a normal C stack;
 * we call main() and pass its return value to ExitProcess. */
.code32
.section .text.entry
.globl _start
_start:
    call main
    pushl %eax
    call ExitProcess
1:  hlt
    jmp 1b

/* tiny compiler-support helpers (no libgcc for freestanding apps) */
.globl __umoddi3
.globl __udivdi3
.globl __divdi3
.globl __moddi3
.globl memcpy
.globl memset
.globl memmove
.globl memcmp
.globl strlen
.globl strcmp
.globl strncmp

memcpy:
    pushl %esi
    pushl %edi
    movl 12(%esp), %edi
    movl 16(%esp), %esi
    movl 20(%esp), %ecx
    movl %edi, %eax
    cld
    rep movsb
    popl %edi
    popl %esi
    ret

memset:
    pushl %edi
    movl 8(%esp), %edi
    movl 12(%esp), %eax
    movl 16(%esp), %ecx
    movl %edi, %edx
    cld
    rep stosb
    movl %edx, %eax
    popl %edi
    ret

memmove:
    pushl %esi
    pushl %edi
    movl 12(%esp), %edi
    movl 16(%esp), %esi
    movl 20(%esp), %ecx
    movl %edi, %eax
    cmpl %esi, %edi
    jbe 1f
    std
    leal -1(%edi,%ecx), %edi
    leal -1(%esi,%ecx), %esi
    rep movsb
    cld
    jmp 2f
1:  cld
    rep movsb
2:  popl %edi
    popl %esi
    ret

memcmp:
    pushl %esi
    pushl %edi
    movl 12(%esp), %edi
    movl 16(%esp), %esi
    movl 20(%esp), %ecx
    xorl %eax, %eax
    cld
    repe cmpsb
    je 1f
    movzbl -1(%edi), %eax
    movzbl -1(%esi), %edx
    subl %edx, %eax
1:  popl %edi
    popl %esi
    ret

strlen:
    movl 4(%esp), %eax
    movl %eax, %edx
1:  cmpb $0, (%edx)
    je 2f
    incl %edx
    jmp 1b
2:  subl %eax, %edx
    movl %edx, %eax
    ret

strcmp:
    movl 4(%esp), %eax
    movl 8(%esp), %edx
1:  movzbl (%eax), %ecx
    movzbl (%edx), %esi
    cmpl %esi, %ecx
    jne 2f
    testl %ecx, %ecx
    je 3f
    incl %eax
    incl %edx
    jmp 1b
2:  subl %esi, %ecx
    movl %ecx, %eax
    ret
3:  xorl %eax, %eax
    ret

strncmp:
    pushl %esi
    movl 8(%esp), %eax
    movl 12(%esp), %edx
    movl 16(%esp), %ecx
1:  testl %ecx, %ecx
    je 3f
    movzbl (%eax), %esi
    movzbl (%edx), %edi
    cmpl %edi, %esi
    jne 2f
    testl %esi, %esi
    je 3f
    incl %eax
    incl %edx
    decl %ecx
    jmp 1b
2:  movl %esi, %eax
    subl %edi, %eax
    popl %esi
    ret
3:  xorl %eax, %eax
    popl %esi
    ret

.section .note.GNU-stack,"",@progbits
