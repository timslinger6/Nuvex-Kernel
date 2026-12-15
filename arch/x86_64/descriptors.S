.section .text
.global nuvex_gdt_load
.type nuvex_gdt_load,@function
nuvex_gdt_load:
    lgdt (%rdi)
    pushq $0x08
    leaq 1f(%rip), %rax
    pushq %rax
    lretq
1:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    xorw %ax, %ax
    movw %ax, %fs
    movw %ax, %gs
    ret

.global nuvex_idt_load
.type nuvex_idt_load,@function
nuvex_idt_load:
    lidt (%rdi)
    ret

.section .note.GNU-stack,"",@progbits
