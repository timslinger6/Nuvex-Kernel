ENTRY(nuvex_kernel_entry)
SECTIONS
{
    . = 1M;
    .text ALIGN(4K) : { KEEP(*(.text.entry)) *(.text .text.*) }
    .rodata ALIGN(4K) : { *(.rodata .rodata.*) }
    .data ALIGN(4K) : { *(.data .data.*) }
    .bss ALIGN(4K) : { *(COMMON) *(.bss .bss.*) }
    /DISCARD/ : { *(.comment) *(.eh_frame) *(.note .note.*) }
}
