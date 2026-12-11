.section .text
.extern irq_dispatch

.macro IRQ_STUB number
.global irq\number
.type irq\number, @function
irq\number:
    pushq $0
    pushq $(32 + \number)
    jmp irq_common
.endm

.global irq_common
.type irq_common, @function
irq_common:
    cld
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rbp
    pushq %rsi
    pushq %rdi
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    movq %rsp, %r12
    movq %r12, %rsi
    movq 120(%r12), %rdi
    andq $-16, %rsp
    call irq_dispatch
    testq %rax, %rax
    jz 1f
    movq %rax, %rsp
    jmp 2f
1:
    movq %r12, %rsp
2:
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rdi
    popq %rsi
    popq %rbp
    popq %rdx
    popq %rcx
    popq %rbx
    popq %rax
    addq $16, %rsp
    iretq

IRQ_STUB 0
IRQ_STUB 1
IRQ_STUB 2
IRQ_STUB 3
IRQ_STUB 4
IRQ_STUB 5
IRQ_STUB 6
IRQ_STUB 7
IRQ_STUB 8
IRQ_STUB 9
IRQ_STUB 10
IRQ_STUB 11
IRQ_STUB 12
IRQ_STUB 13
IRQ_STUB 14
IRQ_STUB 15

.global irq255
.type irq255, @function
irq255:
    pushq $0
    pushq $255
    jmp irq_common

.global irq_apic_timer
.type irq_apic_timer, @function
irq_apic_timer:
    pushq $0
    pushq $48
    jmp irq_common
