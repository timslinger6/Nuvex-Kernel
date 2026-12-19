BITS 16
ORG 0x8000

NEXUSFS_LBA equ 32
NEXUSFS_BUFFER equ 0xB000
INODE_TABLE_BUFFER equ 0xB200
KERNEL_BUFFER equ 0x10000
KERNEL_HEADER_SIZE equ 40
KERNEL_LOAD_ADDRESS equ 0x00100000
KERNEL_MAX_BYTES equ 524288
BIOS_READ_CHUNK_MAX equ 64
E820_BUFFER equ 0x5000
MEMORY_MAP_BUFFER equ 0x6000
BOOT_INFO_ADDRESS equ 0x7500
PAGE_TABLE_BASE equ 0x90000
BOOT_STACK_TOP equ 0x9F000

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti
    mov [boot_drive], dl
    call serial_initialize

    mov si, banner
    call print_both
    mov si, read_message
    call print_both
    call read_nexusfs_superblock
    jc disk_error

    mov si, magic_message
    call print_both
    call verify_nexusfs_superblock
    jc invalid_superblock

    mov si, superblock_ok_message
    call print_both
    call load_inode_table
    jc inode_table_error

    mov eax, 1
    mov edx, 2
    mov si, boot_name
    call find_child
    jc boot_directory_missing
    mov eax, [found_id]
    mov [boot_directory_id], eax

    mov eax, [boot_directory_id]
    mov edx, 1
    mov si, kernel_name
    call find_child
    jc kernel_file_missing

    cmp dword [found_size+4], 0
    jne kernel_file_invalid
    cmp dword [found_size], KERNEL_HEADER_SIZE + 8
    jb kernel_file_invalid
    cmp dword [found_size], KERNEL_MAX_BYTES
    ja kernel_file_invalid
    cmp dword [found_blocks+4], 0
    jne kernel_file_invalid
    cmp dword [found_blocks], 0
    je kernel_file_invalid
    cmp dword [found_blocks], (KERNEL_MAX_BYTES / 512)
    ja kernel_file_invalid
    cmp dword [found_first+4], 0
    jne kernel_file_invalid

    mov eax, [found_size]
    add eax, 511
    shr eax, 9
    cmp eax, [found_blocks]
    jne kernel_file_invalid

    mov eax, [found_first]
    cmp eax, [data_start]
    jb kernel_file_invalid
    add eax, [found_blocks]
    jc kernel_file_invalid
    cmp eax, [total_blocks]
    ja kernel_file_invalid

    mov si, kernel_read_message
    call print_both
    call load_kernel_file
    jc kernel_read_error

    mov esi, KERNEL_BUFFER
    mov ecx, [found_size]
    call crc32
    cmp eax, [found_data_crc]
    jne kernel_data_corrupt

    call validate_kernel_header
    jc kernel_header_invalid

    mov si, kernel_header_ok_message
    call print_both
    call collect_e820
    jc e820_error
    call build_memory_map
    jc memory_map_error
    call initialize_boot_info

    mov si, memory_map_ok_message
    call print_both
    mov si, long_mode_message
    call print_both

    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:protected_mode_entry

read_nexusfs_superblock:
    mov word [dap_count], 1
    mov word [dap_offset], NEXUSFS_BUFFER
    mov word [dap_segment], 0
    mov dword [dap_lba], NEXUSFS_LBA
    mov dword [dap_lba+4], 0
    call bios_read
    ret

verify_nexusfs_superblock:
    mov si, NEXUSFS_BUFFER
    mov di, magic
    mov cx, 8
.compare:
    mov al, [si]
    cmp al, [di]
    jne .bad
    inc si
    inc di
    loop .compare
    cmp dword [NEXUSFS_BUFFER+8], 1
    jne .bad
    cmp dword [NEXUSFS_BUFFER+12], 512
    jne .bad
    mov esi, NEXUSFS_BUFFER
    mov ecx, 508
    call crc32
    cmp eax, [NEXUSFS_BUFFER+508]
    jne .bad
    mov eax, [NEXUSFS_BUFFER+16]
    mov [total_blocks], eax
    cmp dword [NEXUSFS_BUFFER+20], 0
    jne .bad
    mov eax, [NEXUSFS_BUFFER+56]
    mov [data_start], eax
    cmp dword [NEXUSFS_BUFFER+60], 0
    jne .bad
    mov eax, [NEXUSFS_BUFFER+64]
    mov [inode_count], eax
    cmp dword [NEXUSFS_BUFFER+68], 0
    jne .bad
    mov eax, [NEXUSFS_BUFFER+40]
    mov [inode_start], eax
    cmp dword [NEXUSFS_BUFFER+44], 0
    jne .bad
    mov eax, [NEXUSFS_BUFFER+48]
    mov [inode_blocks], eax
    cmp dword [NEXUSFS_BUFFER+52], 0
    jne .bad
    cmp dword [inode_blocks], 0
    je .bad
    cmp dword [inode_blocks], 64
    ja .bad
    cmp dword [inode_count], 1
    jbe .bad
    clc
    ret
.bad:
    stc
    ret

load_inode_table:
    mov eax, [inode_start]
    add eax, NEXUSFS_LBA
    jc .bad
    mov [dap_lba], eax
    mov dword [dap_lba+4], 0
    mov ax, [inode_blocks]
    mov [dap_count], ax
    mov word [dap_offset], 0x0200
    mov word [dap_segment], 0x0B00
    call bios_read
    ret
.bad:
    stc
    ret

load_kernel_file:
    mov eax, [found_first]
    add eax, NEXUSFS_LBA
    jc .bad
    mov [current_lba], eax
    mov eax, [found_blocks]
    mov [remaining_blocks], eax
    mov word [current_segment], 0x1000

.read_chunk:
    mov eax, [remaining_blocks]
    test eax, eax
    jz .done
    cmp eax, BIOS_READ_CHUNK_MAX
    jbe .chunk_size_ready
    mov eax, BIOS_READ_CHUNK_MAX
.chunk_size_ready:
    mov [chunk_blocks], ax
    mov [dap_count], ax
    mov eax, [current_lba]
    mov [dap_lba], eax
    mov dword [dap_lba+4], 0
    mov word [dap_offset], 0
    mov ax, [current_segment]
    mov [dap_segment], ax
    call bios_read
    jc .bad

    movzx eax, word [chunk_blocks]
    sub [remaining_blocks], eax
    add [current_lba], eax
    shl eax, 5
    add [current_segment], ax
    jmp .read_chunk
.done:
    clc
    ret
.bad:
    stc
    ret

validate_kernel_header:
    mov ax, 0x1000
    mov es, ax
    xor si, si
    mov di, kernel_image_magic
    mov cx, 8
.magic_compare:
    mov al, [es:si]
    cmp al, [di]
    jne .bad
    inc si
    inc di
    loop .magic_compare

    cmp dword [es:8], 1
    jne .bad
    cmp dword [es:12], KERNEL_HEADER_SIZE
    jne .bad
    cmp dword [es:16], KERNEL_LOAD_ADDRESS
    jne .bad
    cmp dword [es:20], 0
    jne .bad

    mov eax, [es:24]
    mov [kernel_file_size], eax
    mov edx, [found_size]
    sub edx, KERNEL_HEADER_SIZE
    cmp eax, edx
    jne .bad

    mov eax, [es:28]
    mov [kernel_memory_size], eax
    cmp eax, [kernel_file_size]
    jb .bad
    cmp eax, 0x01000000
    ja .bad
    cmp dword [es:32], 0
    jne .bad
    cmp dword [es:36], 0
    jne .bad

    mov eax, KERNEL_LOAD_ADDRESS
    add eax, [kernel_memory_size]
    jc .bad
    add eax, 0xFFF
    jc .bad
    and eax, 0xFFFFF000
    mov [kernel_end], eax
    clc
    ret
.bad:
    stc
    ret

collect_e820:
    xor ax, ax
    mov es, ax
    mov dword [e820_count], 0
    mov di, E820_BUFFER
    xor ebx, ebx
.next:
    cmp dword [e820_count], 32
    jae .bad
    mov dword [di+20], 1
    push di
    mov eax, 0xE820
    mov edx, 0x534D4150
    mov ecx, 24
    int 0x15
    pop di
    jc .bad
    cmp eax, 0x534D4150
    jne .bad
    cmp ecx, 20
    jb .bad
    add di, 24
    inc dword [e820_count]
    test ebx, ebx
    jnz .next
    cmp dword [e820_count], 0
    je .bad
    clc
    ret
.bad:
    stc
    ret

build_memory_map:
    mov esi, E820_BUFFER
    mov ecx, [e820_count]
    mov edi, MEMORY_MAP_BUFFER
    mov dword [memory_desc_count], 0
.entry:
    test ecx, ecx
    jz .finished
    push ecx

    cmp dword [esi+16], 1
    jne .next
    cmp dword [esi+4], 0
    jne .next
    cmp dword [esi+12], 0
    jne .next

    mov edx, [esi]
    add edx, 0xFFF
    jc .next
    and edx, 0xFFFFF000

    mov eax, [esi]
    add eax, [esi+8]
    jc .next
    and eax, 0xFFFFF000
    cmp eax, edx
    jbe .next

    cmp edx, 0x00100000
    jae .low_memory_checked
    mov edx, 0x00100000
.low_memory_checked:
    cmp edx, [kernel_end]
    jae .range_ready
    cmp eax, [kernel_end]
    jbe .next
    mov edx, [kernel_end]
.range_ready:
    cmp eax, edx
    jbe .next

    sub eax, edx
    shr eax, 12
    push eax
    push edx
    push edi
    xor eax, eax
    mov ecx, 10
    rep stosd
    pop edi
    pop edx
    pop eax
    mov dword [edi], 7
    mov [edi+8], edx
    mov [edi+24], eax
    add edi, 40
    inc dword [memory_desc_count]

.next:
    add esi, 24
    pop ecx
    dec ecx
    jmp .entry

.finished:
    cmp dword [memory_desc_count], 0
    je .bad
    clc
    ret
.bad:
    stc
    ret

initialize_boot_info:
    mov edi, BOOT_INFO_ADDRESS
    xor eax, eax
    mov ecx, 22
    rep stosd
    mov dword [BOOT_INFO_ADDRESS], 0x58424F4F
    mov dword [BOOT_INFO_ADDRESS+4], 0x4E555645
    mov dword [BOOT_INFO_ADDRESS+8], MEMORY_MAP_BUFFER
    mov eax, [memory_desc_count]
    imul eax, 40
    mov [BOOT_INFO_ADDRESS+16], eax
    mov dword [BOOT_INFO_ADDRESS+24], 40
    mov dword [BOOT_INFO_ADDRESS+76], 1
    mov dword [BOOT_INFO_ADDRESS+80], 2
    ret

; Input: EAX=parent inode, EDX=node type, SI=name.
find_child:
    mov [search_parent], eax
    mov [search_type], edx
    mov [search_name], si
    mov ebx, 2
.scan:
    cmp ebx, [inode_count]
    ja .not_found
    mov eax, ebx
    dec eax
    shl eax, 7
    add eax, INODE_TABLE_BUFFER
    mov ebp, eax

    cmp dword [ebp], 0
    je .next
    cmp dword [ebp+4], 0
    jne .next

    push ebx
    mov esi, ebp
    mov ecx, 124
    call crc32
    pop ebx
    cmp eax, [ebp+124]
    jne .next

    mov eax, [ebp+8]
    cmp eax, [search_parent]
    jne .next
    cmp dword [ebp+12], 0
    jne .next
    mov eax, [ebp+40]
    cmp eax, [search_type]
    jne .next

    mov si, [search_name]
    mov di, bp
    add di, 48
.compare_name:
    mov al, [si]
    cmp al, [di]
    jne .next
    test al, al
    jz .found
    inc si
    inc di
    jmp .compare_name

.found:
    mov eax, [ebp]
    mov [found_id], eax
    mov eax, [ebp+16]
    mov [found_size], eax
    mov eax, [ebp+20]
    mov [found_size+4], eax
    mov eax, [ebp+24]
    mov [found_first], eax
    mov eax, [ebp+28]
    mov [found_first+4], eax
    mov eax, [ebp+32]
    mov [found_blocks], eax
    mov eax, [ebp+36]
    mov [found_blocks+4], eax
    mov eax, [ebp+44]
    mov [found_data_crc], eax
    clc
    ret
.next:
    inc ebx
    jmp .scan
.not_found:
    stc
    ret

bios_read:
    mov si, dap
    mov dl, [boot_drive]
    mov ah, 0x42
    int 0x13
    ret

crc32:
    mov eax, 0xFFFFFFFF
.crc_byte:
    test ecx, ecx
    jz .finish
    xor al, [esi]
    inc esi
    mov bl, 8
.crc_bit:
    shr eax, 1
    jnc .no_xor
    xor eax, 0xEDB88320
.no_xor:
    dec bl
    jnz .crc_bit
    dec ecx
    jmp .crc_byte
.finish:
    not eax
    ret

disk_error:
    mov si, disk_error_message
    call print_both
    jmp boot_halt
invalid_superblock:
    mov si, invalid_message
    call print_both
    jmp boot_halt
inode_table_error:
    mov si, inode_table_error_message
    call print_both
    jmp boot_halt
boot_directory_missing:
    mov si, boot_missing_message
    call print_both
    jmp boot_halt
kernel_file_missing:
    mov si, kernel_missing_message
    call print_both
    jmp boot_halt
kernel_file_invalid:
    mov si, kernel_invalid_message
    call print_both
    jmp boot_halt
kernel_read_error:
    mov si, kernel_read_error_message
    call print_both
    jmp boot_halt
kernel_data_corrupt:
    mov si, kernel_data_corrupt_message
    call print_both
    jmp boot_halt
kernel_header_invalid:
    mov si, kernel_header_error_message
    call print_both
    jmp boot_halt
e820_error:
    mov si, e820_error_message
    call print_both
    jmp boot_halt
memory_map_error:
    mov si, memory_map_error_message
    call print_both
    jmp boot_halt

serial_initialize:
    mov dx, 0x3F9
    xor al, al
    out dx, al
    mov dx, 0x3FB
    mov al, 0x80
    out dx, al
    mov dx, 0x3F8
    mov al, 1
    out dx, al
    mov dx, 0x3F9
    xor al, al
    out dx, al
    mov dx, 0x3FB
    mov al, 3
    out dx, al
    mov dx, 0x3FA
    mov al, 0xC7
    out dx, al
    mov dx, 0x3FC
    mov al, 0x0B
    out dx, al
    ret

print_both:
    lodsb
    test al, al
    jz .done
    push ax
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    pop ax
    call serial_write
    jmp print_both
.done:
    ret

serial_write:
    push ax
    push dx
.wait:
    mov dx, 0x3FD
    in al, dx
    test al, 0x20
    jz .wait
    pop dx
    pop ax
    mov dx, 0x3F8
    out dx, al
    ret

boot_drive db 0
total_blocks dd 0
data_start dd 0
inode_start dd 0
inode_blocks dd 0
inode_count dd 0
search_parent dd 0
search_type dd 0
search_name dw 0
boot_directory_id dd 0
found_id dd 0
found_size dq 0
found_first dq 0
found_blocks dq 0
found_data_crc dd 0
current_lba dd 0
remaining_blocks dd 0
current_segment dw 0
chunk_blocks dw 0
kernel_file_size dd 0
kernel_memory_size dd 0
kernel_end dd 0
e820_count dd 0
memory_desc_count dd 0

align 4
dap:
    db 0x10, 0
dap_count: dw 1
dap_offset: dw NEXUSFS_BUFFER
dap_segment: dw 0
dap_lba: dq NEXUSFS_LBA

magic db 'NEXUSFS1'
kernel_image_magic db 'NUVEXBIN'
boot_name db 'BOOT', 0
kernel_name db 'KERNEL.BIN', 0

gdt_start:
    dq 0
    dq 0x00CF9A000000FFFF
    dq 0x00CF92000000FFFF
    dq 0x00AF9A000000FFFF
gdt_end:
gdt_descriptor:
    dw gdt_end-gdt_start-1
    dd gdt_start

banner db 13,10,'NUVEX KERNEL - CUSTOM BIOS BOOTLOADER',13,10,0
read_message db 'Stage 2: reading NexusFS superblock at disk LBA 32...',13,10,0
magic_message db 'NexusFS superblock magic detected.',13,10,0
superblock_ok_message db 'NexusFS superblock CRC32: PASS',13,10,'NexusFS inode table loaded.',13,10,0
kernel_read_message db 'NexusFS: found /BOOT/KERNEL.BIN; loading kernel image...',13,10,0
kernel_header_ok_message db 'NexusFS inode CRC32: PASS',13,10,'NexusFS file data CRC32: PASS',13,10,'Kernel image header: PASS',13,10,0
memory_map_ok_message db 'BIOS E820 memory map normalized: PASS',13,10,0
long_mode_message db 'Entering x86_64 long mode and starting Nuvex Kernel...',13,10,0
disk_error_message db 'BIOS disk read failed at NexusFS superblock.',13,10,0
invalid_message db 'NexusFS superblock validation failed.',13,10,0
inode_table_error_message db 'NexusFS inode table read failed or is too large.',13,10,0
boot_missing_message db 'NexusFS: /BOOT directory not found or inode invalid.',13,10,0
kernel_missing_message db 'NexusFS: /BOOT/KERNEL.BIN not found or inode invalid.',13,10,0
kernel_invalid_message db 'NexusFS: kernel inode has invalid size or extent.',13,10,0
kernel_read_error_message db 'NexusFS: kernel data block read failed.',13,10,0
kernel_data_corrupt_message db 'NexusFS: kernel file data checksum mismatch.',13,10,0
kernel_header_error_message db 'NexusFS: kernel image header invalid.',13,10,0
e820_error_message db 'BIOS E820 memory map collection failed.',13,10,0
memory_map_error_message db 'BIOS memory map normalization failed.',13,10,0

BITS 32
protected_mode_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov esp, BOOT_STACK_TOP
    cld

    mov esi, KERNEL_BUFFER + KERNEL_HEADER_SIZE
    mov edi, KERNEL_LOAD_ADDRESS
    mov ecx, [kernel_file_size]
    rep movsb

    mov eax, [kernel_memory_size]
    sub eax, [kernel_file_size]
    mov ecx, eax
    mov edi, KERNEL_LOAD_ADDRESS
    add edi, [kernel_file_size]
    xor eax, eax
    rep stosb

    mov edi, PAGE_TABLE_BASE
    xor eax, eax
    mov ecx, 6144
    rep stosd

    mov dword [PAGE_TABLE_BASE], PAGE_TABLE_BASE + 0x1000 + 3
    mov dword [PAGE_TABLE_BASE+4], 0
    mov dword [PAGE_TABLE_BASE+0x1000], PAGE_TABLE_BASE + 0x2000 + 3
    mov dword [PAGE_TABLE_BASE+0x1004], 0
    mov dword [PAGE_TABLE_BASE+0x1008], PAGE_TABLE_BASE + 0x3000 + 3
    mov dword [PAGE_TABLE_BASE+0x100C], 0
    mov dword [PAGE_TABLE_BASE+0x1010], PAGE_TABLE_BASE + 0x4000 + 3
    mov dword [PAGE_TABLE_BASE+0x1014], 0
    mov dword [PAGE_TABLE_BASE+0x1018], PAGE_TABLE_BASE + 0x5000 + 3
    mov dword [PAGE_TABLE_BASE+0x101C], 0

    mov edi, PAGE_TABLE_BASE + 0x2000
    xor ebx, ebx
    mov ecx, 2048
.fill_page_directories:
    mov eax, ebx
    or eax, 0x83
    mov [edi], eax
    mov dword [edi+4], 0
    add ebx, 0x200000
    add edi, 8
    loop .fill_page_directories

    mov eax, cr0
    and eax, ~(1 << 2)
    or eax, (1 << 1) | (1 << 5)
    mov cr0, eax
    fninit

    mov eax, cr4
    or eax, (1 << 5) | (1 << 9) | (1 << 10)
    mov cr4, eax

    mov eax, PAGE_TABLE_BASE
    mov cr3, eax

    mov ecx, 0xC0000080
    rdmsr
    or eax, 1 << 8
    wrmsr

    mov eax, cr0
    or eax, 1 << 31
    mov cr0, eax
    jmp 0x18:long_mode_entry

BITS 64
long_mode_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov rsp, BOOT_STACK_TOP
    and rsp, -16
    mov rcx, BOOT_INFO_ADDRESS
    mov rax, KERNEL_LOAD_ADDRESS
    jmp rax

BITS 16
boot_halt:
    cli
    hlt
    jmp boot_halt

times 12288-($-$$) db 0
