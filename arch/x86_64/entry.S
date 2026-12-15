.section .text.entry
.global nuvex_kernel_entry
.type nuvex_kernel_entry,@function
.extern nuvex_kernel_main

nuvex_kernel_entry:
    cli
    lea nuvex_boot_stack_top(%rip), %rsp
    andq $-16, %rsp
    movq %rcx, %rdi
    call nuvex_kernel_main
1:
    cli
    hlt
    jmp 1b

.section .bss
.align 16
nuvex_boot_stack:
    .skip 65536
nuvex_boot_stack_top:

.section .note.GNU-stack,"",@progbits
