BITS 16
ORG 0x7C00

STAGE2_LBA equ 1
STAGE2_SECTORS equ 24
STAGE2_SEGMENT equ 0x0800

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti
    mov [boot_drive], dl

    mov si, dap
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc disk_error

    mov dl, [boot_drive]
    jmp STAGE2_SEGMENT:0x0000

disk_error:
    mov si, error_message
.print:
    lodsb
    test al, al
    jz .halt
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp .print
.halt:
    cli
    hlt
    jmp .halt

boot_drive db 0
error_message db 'NUVEX BIOS: stage2 read failed', 0

align 4
dap:
    db 0x10, 0
    dw STAGE2_SECTORS
    dw 0x0000
    dw STAGE2_SEGMENT
    dq STAGE2_LBA

times 510-($-$$) db 0
dw 0xAA55
