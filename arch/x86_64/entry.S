.section .text.entry
.global nuvex_kernel_entry
.type nuvex_kernel_entry,@function
.extern nuvex_kernel_main
.extern __stack_chk_guard

nuvex_kernel_entry:
    cli
    lea nuvex_boot_stack_top(%rip), %rsp
    andq $-16, %rsp

    /* Seed the global stack canary before entering instrumented C code. */
    movq %rcx, %rdi
    movl $1, %eax
    cpuid
    btl $30, %ecx
    jnc .Lstack_canary_tsc

    movl $10, %r8d
.Lstack_canary_rdrand:
    rdrand %rax
    jc .Lstack_canary_ready
    decl %r8d
    jnz .Lstack_canary_rdrand

.Lstack_canary_tsc:
    rdtsc
    shlq $32, %rdx
    orq %rdx, %rax
    xorq %rsp, %rax
    movabsq $0x9E3779B97F4A7C00, %r9
    xorq %r9, %rax

.Lstack_canary_ready:
    andq $-256, %rax
    testq %rax, %rax
    jnz .Lstack_canary_store
    movabsq $0xA5C3D7E9B1F24600, %rax
.Lstack_canary_store:
    movq %rax, __stack_chk_guard(%rip)

    call nuvex_kernel_main
1:
    cli
    hlt
    jmp 1b

.section .bss.stack,"aw",@nobits
.balign 4096
.global nuvex_boot_stack_guard_start
nuvex_boot_stack_guard_start:
    .skip 4096
.global nuvex_boot_stack_start
nuvex_boot_stack_start:
    .skip 65536
.global nuvex_boot_stack_top
nuvex_boot_stack_top:

.section .bss.stack_canary,"aw",@nobits
.balign 8
.global __stack_chk_guard
__stack_chk_guard:
    .quad 0

.section .note.GNU-stack,"",@progbits
