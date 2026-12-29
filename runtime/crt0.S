# SPDX-License-Identifier: MIT
# MS x64 entry: argc, argv and the user API. The kernel owns image cleanup.
.text
#ifndef EDOS_RUNTIME_LIBRARY
.globl _start
_start:
    subq $40, %rsp
    movl %ecx, %edi
    movq %rdx, %rsi
    movq %r8, %rcx
    call efi64dos_init
    movl %eax, %ecx
    testl %eax, %eax
    jnz _exit
    movl %edi, %ecx
    movq %rsi, %rdx
    movq environ(%rip), %r8
    call main
    movl %eax, %ecx
    call exit
    ud2

#endif

#ifndef EDOS_ENTRY_ONLY
.globl _exit
_exit:
    # SYS_EXIT_GROUP bypasses stdio and atexit, including in a fork child.
    movl %ecx, %r10d
    movl $84, %eax
    syscall
    ud2

# Version 1 stores the complete interrupted context on the supervisor side.
.globl edos_signal_entry
edos_signal_entry:
    cld
    andq $-16,%rsp
    subq $32,%rsp
    call edos_deliver_signal
    movl $78,%eax
    syscall
    ud2

# The child receives a fresh stack. Preserve the callback and its argument
# in registers saved by the fork frame, never via the parent's stack.
.globl edos_clone
edos_clone:
    pushq %r12
    pushq %r13
    movq %rdx,%r12
    movq %r8,%r13
    movq %rcx,%r10
    movl $79,%eax
    syscall
    testq %rax,%rax
    jz cloneChild
    popq %r13
    popq %r12
    ret
cloneChild:
    subq $32,%rsp
    movq %r13,%rcx
    call *%r12
    movl %eax,%r10d
    xorl %eax,%eax
    syscall
    ud2
#endif
