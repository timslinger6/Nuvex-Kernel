ENTRY(nuvex_kernel_entry)

SECTIONS
{
    . = 1M;
    __kernel_start = .;

    .text ALIGN(4K) :
    {
        __kernel_text_start = .;
        KEEP(*(.text.entry))
        *(.text .text.*)
        __kernel_text_end = .;
    }

    .rodata ALIGN(4K) :
    {
        __kernel_rodata_start = .;
        *(.rodata .rodata.*)
        __kernel_rodata_end = .;
    }

    .data ALIGN(4K) :
    {
        __kernel_data_start = .;
        *(.data .data.*)
        *(.got .got.* .got.plt .igot.plt)
        __kernel_data_end = .;
    }

    __kernel_file_end = .;

    .bss ALIGN(4K) :
    {
        __kernel_bss_start = .;
        *(.bss.stack)
        *(.bss.stack_canary)
        *(COMMON)
        *(.bss .bss.*)
        __kernel_bss_end = .;
    }

    __kernel_end = ALIGN(., 4K);

    /DISCARD/ : { *(.comment) *(.eh_frame) *(.note .note.*) }
}
