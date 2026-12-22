#include "linux_switch_offsets.h"

#if !defined(__x86_64__)
#error "The Linux context switch assembly requires x86-64"
#endif

.text

.globl capture_cpu_state
.hidden capture_cpu_state
.type capture_cpu_state, @function
capture_cpu_state:
    pushq %rax
    pushfq
    popq %rax
    testq %rdi, %rdi
    jz .Lcapture_invalid

    movq %rax, CPU_STATE_RFLAGS_OFFSET(%rdi)
    popq %rax

    movq %r15, CPU_STATE_R15_OFFSET(%rdi)
    movq %r14, CPU_STATE_R14_OFFSET(%rdi)
    movq %r13, CPU_STATE_R13_OFFSET(%rdi)
    movq %r12, CPU_STATE_R12_OFFSET(%rdi)
    movq %r11, CPU_STATE_R11_OFFSET(%rdi)
    movq %r10, CPU_STATE_R10_OFFSET(%rdi)
    movq %r9, CPU_STATE_R9_OFFSET(%rdi)
    movq %r8, CPU_STATE_R8_OFFSET(%rdi)
    movq %rdi, CPU_STATE_RDI_OFFSET(%rdi)
    movq %rsi, CPU_STATE_RSI_OFFSET(%rdi)
    movq %rbp, CPU_STATE_RBP_OFFSET(%rdi)
    movq %rbx, CPU_STATE_RBX_OFFSET(%rdi)
    movq %rdx, CPU_STATE_RDX_OFFSET(%rdi)
    movq %rcx, CPU_STATE_RCX_OFFSET(%rdi)
    movq %rax, CPU_STATE_RAX_OFFSET(%rdi)
    leaq 8(%rsp), %rax
    movq %rax, CPU_STATE_RSP_OFFSET(%rdi)
    movq (%rsp), %rax
    movq %rax, CPU_STATE_RIP_OFFSET(%rdi)

    movl $1, %eax
    cpuid
    andl $0x0c000000, %ecx
    cmpl $0x0c000000, %ecx
    jne .Lcapture_fxsave

    movl $0x0d, %eax
    xorl %ecx, %ecx
    cpuid
    cmpl $CPU_STATE_COOPERATIVE_XSTATE_CAPACITY, %ebx
    ja .Lcapture_fxsave

    xorl %ecx, %ecx
    xgetbv
    movl %eax, CPU_STATE_XSAVE_MASK_OFFSET(%rdi)
    movl %edx, CPU_STATE_XSAVE_MASK_OFFSET + 4(%rdi)
    xsave64 CPU_STATE_COOPERATIVE_XSTATE_OFFSET(%rdi)
    movq $1, CPU_STATE_XSAVE_ENABLED_OFFSET(%rdi)
    jmp .Lcapture_done

.Lcapture_fxsave:
    fxsave64 CPU_STATE_COOPERATIVE_XSTATE_OFFSET(%rdi)
    movq $0, CPU_STATE_XSAVE_MASK_OFFSET(%rdi)
    movq $0, CPU_STATE_XSAVE_ENABLED_OFFSET(%rdi)

.Lcapture_done:
    movq CPU_STATE_RBX_OFFSET(%rdi), %rbx
    /* A fresh capture returns zero; resume_cpu_state returns one. */
    movl $0, %eax
    ret

.Lcapture_invalid:
    popq %rax
    movl $-22, %eax
    ret
.size capture_cpu_state, .-capture_cpu_state

.globl resume_cpu_state
.hidden resume_cpu_state
.type resume_cpu_state, @function
resume_cpu_state:
    testq %rdi, %rdi
    jz .Lresume_invalid

    cmpq $0, CPU_STATE_XSAVE_ENABLED_OFFSET(%rdi)
    je .Lresume_fxrstor
    movl CPU_STATE_XSAVE_MASK_OFFSET(%rdi), %eax
    movl CPU_STATE_XSAVE_MASK_OFFSET + 4(%rdi), %edx
    xrstor64 CPU_STATE_COOPERATIVE_XSTATE_OFFSET(%rdi)
    jmp .Lresume_registers

.Lresume_fxrstor:
    fxrstor64 CPU_STATE_COOPERATIVE_XSTATE_OFFSET(%rdi)

.Lresume_registers:
    movq CPU_STATE_R15_OFFSET(%rdi), %r15
    movq CPU_STATE_R14_OFFSET(%rdi), %r14
    movq CPU_STATE_R13_OFFSET(%rdi), %r13
    movq CPU_STATE_R12_OFFSET(%rdi), %r12
    movq CPU_STATE_R11_OFFSET(%rdi), %r11
    movq CPU_STATE_R10_OFFSET(%rdi), %r10
    movq CPU_STATE_R9_OFFSET(%rdi), %r9
    movq CPU_STATE_R8_OFFSET(%rdi), %r8
    movq CPU_STATE_RSI_OFFSET(%rdi), %rsi
    movq CPU_STATE_RBP_OFFSET(%rdi), %rbp
    movq CPU_STATE_RBX_OFFSET(%rdi), %rbx
    movq CPU_STATE_RDX_OFFSET(%rdi), %rdx
    movq CPU_STATE_RCX_OFFSET(%rdi), %rcx

    movq CPU_STATE_RSP_OFFSET(%rdi), %rsp
    pushq CPU_STATE_RFLAGS_OFFSET(%rdi)
    popfq
    movq CPU_STATE_RIP_OFFSET(%rdi), %rax
    movq %rax, -8(%rsp)
    leaq -8(%rsp), %rsp
    movq CPU_STATE_RDI_OFFSET(%rdi), %rdi
    movl $1, %eax
    ret

.Lresume_invalid:
    movl $-22, %eax
    ret
.size resume_cpu_state, .-resume_cpu_state

.section .note.GNU-stack,"",@progbits
