.section .text
.extern nuvex_exception_dispatch
.extern nuvex_irq_dispatch

.macro ISR_NOERR number
.global nuvex_isr\number
.type nuvex_isr\number,@function
nuvex_isr\number:
    pushq $0
    pushq $\number
    jmp nuvex_isr_common
.endm

.macro ISR_ERROR number
.global nuvex_isr\number
.type nuvex_isr\number,@function
nuvex_isr\number:
    pushq $\number
    jmp nuvex_isr_common
.endm

.macro IRQ_STUB number, vector
.global nuvex_irq\number
.type nuvex_irq\number,@function
nuvex_irq\number:
    pushq $0
    pushq $\vector
    jmp nuvex_irq_common
.endm

ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERROR 8
ISR_NOERR 9
ISR_ERROR 10
ISR_ERROR 11
ISR_ERROR 12
ISR_ERROR 13
ISR_ERROR 14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERROR 17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERROR 21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERROR 29
ISR_ERROR 30
ISR_NOERR 31

IRQ_STUB 0, 32
IRQ_STUB 1, 33
IRQ_STUB 2, 34
IRQ_STUB 3, 35
IRQ_STUB 4, 36
IRQ_STUB 5, 37
IRQ_STUB 6, 38
IRQ_STUB 7, 39
IRQ_STUB 8, 40
IRQ_STUB 9, 41
IRQ_STUB 10, 42
IRQ_STUB 11, 43
IRQ_STUB 12, 44
IRQ_STUB 13, 45
IRQ_STUB 14, 46
IRQ_STUB 15, 47

nuvex_isr_common:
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
    movq 120(%rsp), %rdi
    movq 128(%rsp), %rsi
    andq $-16, %rsp
    call nuvex_exception_dispatch
1:
    cli
    hlt
    jmp 1b

nuvex_irq_common:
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
    movq 120(%rsp), %rdi
    movq %rsp, %r12
    andq $-16, %rsp
    call nuvex_irq_dispatch
    movq %r12, %rsp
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

.section .rodata
.align 8
.global nuvex_isr_stub_table
nuvex_isr_stub_table:
    .quad nuvex_isr0, nuvex_isr1, nuvex_isr2, nuvex_isr3
    .quad nuvex_isr4, nuvex_isr5, nuvex_isr6, nuvex_isr7
    .quad nuvex_isr8, nuvex_isr9, nuvex_isr10, nuvex_isr11
    .quad nuvex_isr12, nuvex_isr13, nuvex_isr14, nuvex_isr15
    .quad nuvex_isr16, nuvex_isr17, nuvex_isr18, nuvex_isr19
    .quad nuvex_isr20, nuvex_isr21, nuvex_isr22, nuvex_isr23
    .quad nuvex_isr24, nuvex_isr25, nuvex_isr26, nuvex_isr27
    .quad nuvex_isr28, nuvex_isr29, nuvex_isr30, nuvex_isr31

.align 8
.global nuvex_irq_stub_table
nuvex_irq_stub_table:
    .quad nuvex_irq0, nuvex_irq1, nuvex_irq2, nuvex_irq3
    .quad nuvex_irq4, nuvex_irq5, nuvex_irq6, nuvex_irq7
    .quad nuvex_irq8, nuvex_irq9, nuvex_irq10, nuvex_irq11
    .quad nuvex_irq12, nuvex_irq13, nuvex_irq14, nuvex_irq15

.section .note.GNU-stack,"",@progbits
