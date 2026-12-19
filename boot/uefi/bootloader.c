#include "uefi.h"
#include <nuvex/boot_info.h>
#ifndef NUVEX_DEBUG_BUILD
#define NUVEX_DEBUG_BUILD 0
#endif

void *memset(void *destination, int value, size_t count)
{
    volatile uint8_t *bytes = (volatile uint8_t *)destination;
    for (size_t i = 0; i < count; ++i) bytes[i] = (uint8_t)value;
    return destination;
}

void *memcpy(void *destination, const void *source, size_t count)
{
    volatile uint8_t *out = (volatile uint8_t *)destination;
    const volatile uint8_t *in = (const volatile uint8_t *)source;
    for (size_t i = 0; i < count; ++i) out[i] = in[i];
    return destination;
}

#define EFIAPI
#define BOOT_FN(Type, Index) ((Type)(g_bs->Functions[Index]))

#if NUVEX_DEBUG_BUILD
static EFI_SYSTEM_TABLE *g_st;
#endif
static EFI_SIMPLE_TEXT_INPUT_PROTOCOL *g_in;
static EFI_BOOT_SERVICES *g_bs;
static EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *g_out;

static const EFI_GUID g_loaded_image_guid = {0x5B1B31A1,0x9562,0x11D2,{0x8E,0x3F,0x00,0xA0,0xC9,0x69,0x72,0x3B}};
static const EFI_GUID g_simple_fs_guid = {0x964E5B22,0x6459,0x11D2,{0x8E,0x39,0x00,0xA0,0xC9,0x69,0x72,0x3B}};
static const EFI_GUID g_gop_guid = {0x9042A9DE,0x23DC,0x4A38,{0x96,0xFB,0x7A,0xDE,0xD0,0x80,0x51,0x6A}};

typedef struct {
    uint64_t Revision;
    EFI_HANDLE ParentHandle;
    EFI_SYSTEM_TABLE *SystemTable;
    EFI_HANDLE DeviceHandle;
} EFI_LOADED_IMAGE_PROTOCOL;

typedef EFI_STATUS (*EFI_HANDLE_PROTOCOL)(EFI_HANDLE, EFI_GUID *, void **);
typedef EFI_STATUS (*EFI_LOCATE_PROTOCOL)(EFI_GUID *, void *, void **);
typedef EFI_STATUS (*EFI_ALLOCATE_POOL)(uint32_t, UINTN, void **);
typedef EFI_STATUS (*EFI_FREE_POOL)(void *);
typedef EFI_STATUS (*EFI_ALLOCATE_PAGES)(uint32_t, uint32_t, UINTN, uint64_t *);
typedef EFI_STATUS (*EFI_GET_MEMORY_MAP)(UINTN *, EFI_MEMORY_DESCRIPTOR *, UINTN *, UINTN *, uint32_t *);
typedef EFI_STATUS (*EFI_EXIT_BOOT_SERVICES)(EFI_HANDLE, UINTN);
typedef EFI_STATUS (*EFI_STALL)(uint64_t);
typedef EFI_STATUS (*EFI_FILE_OPEN)(EFI_FILE_PROTOCOL *, EFI_FILE_PROTOCOL **, CHAR16 *, uint64_t, uint64_t);
typedef EFI_STATUS (*EFI_FILE_CLOSE)(EFI_FILE_PROTOCOL *);
typedef void (*KERNEL_ENTRY)(nuvex_boot_info_t *);

EFI_STATUS efi_main(EFI_HANDLE image_handle, EFI_SYSTEM_TABLE *system_table);
static void *volatile g_relocation_anchor = (void *)&efi_main;

typedef struct {
    unsigned char Magic[16];
    uint16_t Type;
    uint16_t Machine;
    uint32_t Version;
    uint64_t Entry;
    uint64_t ProgramHeaderOffset;
    uint64_t SectionHeaderOffset;
    uint32_t Flags;
    uint16_t HeaderSize;
    uint16_t ProgramHeaderSize;
    uint16_t ProgramHeaderCount;
    uint16_t SectionHeaderSize;
    uint16_t SectionHeaderCount;
    uint16_t SectionNameIndex;
} ELF64_HEADER;

typedef struct {
    uint32_t Type;
    uint32_t Flags;
    uint64_t Offset;
    uint64_t VirtualAddress;
    uint64_t PhysicalAddress;
    uint64_t FileSize;
    uint64_t MemorySize;
    uint64_t Alignment;
} ELF64_PROGRAM_HEADER;

static void print(const CHAR16 *text)
{
    g_out->OutputString(g_out, (CHAR16 *)text);
}

static void clear_screen(void)
{
    g_out->SetAttribute(g_out, 0x1F);
    g_out->ClearScreen(g_out);
}

static uint16_t wait_key(void)
{
    EFI_INPUT_KEY key;
    while (1) {
        if (g_in->ReadKeyStroke(g_in, &key) == EFI_SUCCESS && key.UnicodeChar != 0)
            return key.UnicodeChar;
        ((EFI_STALL)g_bs->Functions[28])(10000);
    }
}
static _Noreturn void boot_failure(const CHAR16 *detail)
{
    clear_screen();
    g_out->SetAttribute(g_out,0x4FU);
    print(L"\r\n  NUVEX BOOT FAILURE\r\n");
    print(L"  ==================\r\n\r\n");
    g_out->SetAttribute(g_out,0x1FU);
    print(detail);
    print(L"\r\n\r\nThe kernel was not started. Check the boot files and try again.\r\n");
    print(L"Press any key to keep this screen open.\r\n");
    for (;;) (void)wait_key();
}

#if NUVEX_DEBUG_BUILD
static uint32_t show_debug_menu(void)
{
    clear_screen();
    print(L"\r\n");
    print(L"  N U V E X   K E R N E L   /   U E F I   B O O T   M E N U\r\n");
    print(L"  =========================================================\r\n\r\n");
    print(L"  DEBUG BUILD  |  x86_64  |  UEFI\r\n\r\n");
    print(L"  [1] Boot kernel normally\r\n");
    print(L"  [2] Standard kernel panic test\r\n");
    print(L"  [3] Long panic message / text wrapping test\r\n");
    print(L"  [4] Serial diagnostics test (COM1)\r\n");
    print(L"  [5] Framebuffer graphics test\r\n");
    print(L"  [6] UEFI memory map test\r\n");
    print(L"  [7] CPU halt test (no panic screen)\r\n");
    print(L"  [8] CPU exception handler test\r\n");
    print(L"  [9] Hardware interrupt and timer test\r\n");
    print(L"  [R] Reboot system\r\n\r\n");
    print(L"  Select an option: ");

    for (;;) {
        uint16_t key = wait_key();
        if (key >= '1' && key <= '9') return (uint32_t)(key - '0');
        if (key == 'r' || key == 'R') return 0x100U;
    }
}

#endif

static void *allocate_pool(UINTN size)
{
    void *buffer = 0;
    if (EFI_ERROR(((EFI_ALLOCATE_POOL)g_bs->Functions[5])(2, size, &buffer))) return 0;
    return buffer;
}

static int read_kernel(EFI_HANDLE image_handle, void **image_data, UINTN *image_size)
{
    EFI_LOADED_IMAGE_PROTOCOL *loaded = 0;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs = 0;
    EFI_FILE_PROTOCOL *root = 0;
    EFI_FILE_PROTOCOL *file = 0;
    UINTN size = 0;
    CHAR16 path[] = L"\\nuvex-kernel.elf";

    if (EFI_ERROR(((EFI_HANDLE_PROTOCOL)g_bs->Functions[16])(image_handle, (EFI_GUID *)&g_loaded_image_guid, (void **)&loaded))) return 0;
    if (EFI_ERROR(((EFI_HANDLE_PROTOCOL)g_bs->Functions[16])(loaded->DeviceHandle, (EFI_GUID *)&g_simple_fs_guid, (void **)&fs))) return 0;
    if (EFI_ERROR(fs->OpenVolume(fs, &root))) return 0;

    EFI_FILE_OPEN open_file = (EFI_FILE_OPEN)((void **)root)[1];
    if (EFI_ERROR(open_file(root, &file, path, 1, 0))) return 0;

    typedef EFI_STATUS (*FILE_SET_POSITION)(EFI_FILE_PROTOCOL *, uint64_t);
    typedef EFI_STATUS (*FILE_GET_POSITION)(EFI_FILE_PROTOCOL *, uint64_t *);
    FILE_SET_POSITION set_position = (FILE_SET_POSITION)((void **)file)[7];
    FILE_GET_POSITION get_position = (FILE_GET_POSITION)((void **)file)[6];

    if (EFI_ERROR(set_position(file, UINT64_MAX)) ||
        EFI_ERROR(get_position(file, (uint64_t *)&size)) ||
        size == 0 || size > (64U * 1024U * 1024U) || EFI_ERROR(set_position(file, 0))) {
        ((EFI_FILE_CLOSE)((void **)file)[2])(file);
        return 0;
    }

    void *buffer = allocate_pool(size);
    if (buffer == 0) {
        ((EFI_FILE_CLOSE)((void **)file)[2])(file);
        return 0;
    }

    UINTN actual = size;
    EFI_STATUS status = file->Read(file, &actual, buffer);
    ((EFI_FILE_CLOSE)((void **)file)[2])(file);
    if (EFI_ERROR(status) || actual < sizeof(ELF64_HEADER)) return 0;

    *image_data = buffer;
    *image_size = actual;
    return 1;
}

static int load_elf(void *image_data, UINTN image_size, uint64_t *entry)
{
    ELF64_HEADER *header = (ELF64_HEADER *)image_data;
    if (header->Magic[0] != 0x7F || header->Magic[1] != 'E' ||
        header->Magic[2] != 'L' || header->Magic[3] != 'F' ||
        header->Magic[4] != 2 || header->Type != 2 ||
        header->Machine != 62 || header->Version != 1 ||
        header->ProgramHeaderSize < sizeof(ELF64_PROGRAM_HEADER)) return 0;

    if (header->ProgramHeaderOffset > image_size ||
        (uint64_t)header->ProgramHeaderCount * header->ProgramHeaderSize >
        image_size - header->ProgramHeaderOffset) return 0;

    int entry_is_executable = 0;
    for (uint16_t i = 0; i < header->ProgramHeaderCount; ++i) {
        ELF64_PROGRAM_HEADER *ph = (ELF64_PROGRAM_HEADER *)
            ((uint8_t *)image_data + header->ProgramHeaderOffset + (uint64_t)i * header->ProgramHeaderSize);

        if (ph->Type != 1 || ph->MemorySize == 0) continue;
        if ((ph->Flags & 1U) != 0U && header->Entry >= ph->PhysicalAddress &&
            header->Entry - ph->PhysicalAddress < ph->MemorySize) entry_is_executable = 1;
        if (ph->FileSize > ph->MemorySize || ph->Offset > image_size ||
            ph->FileSize > image_size - ph->Offset) return 0;

        uint64_t base = ph->PhysicalAddress & ~0xFFFULL;
        uint64_t end = ph->PhysicalAddress + ph->MemorySize;
        if (end < ph->PhysicalAddress) return 0;
        uint64_t pages = ((end - base) + 0xFFFULL) / 0x1000ULL;
        uint64_t allocation = base;

        EFI_STATUS status = ((EFI_ALLOCATE_PAGES)g_bs->Functions[2])(
            EFI_ALLOCATE_ADDRESS, EFI_LOADER_DATA, (UINTN)pages, &allocation);
        if (EFI_ERROR(status)) return 0;

        uint8_t *destination = (uint8_t *)(uintptr_t)ph->PhysicalAddress;
        const uint8_t *source = (const uint8_t *)image_data + ph->Offset;
        for (uint64_t b = 0; b < ph->FileSize; ++b) destination[b] = source[b];
        for (uint64_t b = ph->FileSize; b < ph->MemorySize; ++b) destination[b] = 0;
    }

    if (!entry_is_executable) return 0;
    *entry = header->Entry;
    return 1;
}

static int get_framebuffer(nuvex_boot_info_t *info)
{
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = 0;
    if (EFI_ERROR(((EFI_LOCATE_PROTOCOL)g_bs->Functions[37])((EFI_GUID *)&g_gop_guid, 0, (void **)&gop))) return 0;
    if (gop == 0 || gop->Mode == 0 || gop->Mode->Info == 0) return 0;

    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *mode = gop->Mode->Info;
    info->framebuffer_address = gop->Mode->FrameBufferBase;
    info->framebuffer_size = gop->Mode->FrameBufferSize;
    info->framebuffer_width = mode->HorizontalResolution;
    info->framebuffer_height = mode->VerticalResolution;
    info->framebuffer_pitch = (uint64_t)mode->PixelsPerScanLine * 4U;
    info->framebuffer_pixel_format = mode->PixelFormat;
    if (info->framebuffer_address == 0 || mode->PixelFormat > 1 ||
        mode->PixelsPerScanLine < mode->HorizontalResolution ||
        info->framebuffer_pitch == 0 ||
        info->framebuffer_height > UINT64_MAX / info->framebuffer_pitch) return 0;
    return info->framebuffer_pitch * info->framebuffer_height <= info->framebuffer_size;
}

static int exit_services_and_enter(EFI_HANDLE image_handle, uint64_t entry, nuvex_boot_info_t *info)
{
    UINTN map_size = 0;
    UINTN map_key = 0;
    UINTN descriptor_size = 0;
    uint32_t descriptor_version = 0;
    EFI_STATUS status = ((EFI_GET_MEMORY_MAP)g_bs->Functions[4])(
        &map_size, 0, &map_key, &descriptor_size, &descriptor_version);

    if (status != EFI_BUFFER_TOO_SMALL || descriptor_size == 0) return 0;
    map_size += descriptor_size * 8U;
    void *map = allocate_pool(map_size);
    if (map == 0) return 0;

    status = ((EFI_GET_MEMORY_MAP)g_bs->Functions[4])(
        &map_size, (EFI_MEMORY_DESCRIPTOR *)map, &map_key, &descriptor_size, &descriptor_version);
    if (EFI_ERROR(status)) return 0;

    info->memory_map_address = (uint64_t)(uintptr_t)map;
    info->memory_map_size = map_size;
    info->memory_map_descriptor_size = descriptor_size;

    status = ((EFI_EXIT_BOOT_SERVICES)g_bs->Functions[26])(image_handle, map_key);
    if (EFI_ERROR(status)) return 0;

    ((KERNEL_ENTRY)(uintptr_t)entry)(info);
    return 1;
}

#if NUVEX_DEBUG_BUILD
static void reboot(void)
{
    typedef void (*RESET_SYSTEM)(uint32_t, EFI_STATUS, UINTN, void *);
    void **runtime = (void **)g_st->RuntimeServices;
    ((RESET_SYSTEM)runtime[13])(0, EFI_SUCCESS, 0, 0);
}

#endif

EFI_STATUS efi_main(EFI_HANDLE image_handle, EFI_SYSTEM_TABLE *system_table)
{
    if (g_relocation_anchor == 0) return EFI_SUCCESS;
#if NUVEX_DEBUG_BUILD
    g_st = system_table;
#endif
    g_in = system_table->ConIn;
    g_bs = system_table->BootServices;
    g_out = system_table->ConOut;

#if NUVEX_DEBUG_BUILD
    uint32_t choice = show_debug_menu();
    if (choice == 0x100U) {
        print(L"\r\nRebooting...\r\n");
        reboot();
        return EFI_SUCCESS;
    }
#else
    uint32_t choice = NUVEX_DEBUG_NORMAL;
    clear_screen();
    print(L"NUVEX KERNEL 0.5.0 RELEASE BOOT\r\n");
    print(L"Starting kernel...\r\n");
#endif

    clear_screen();
    print(L"\r\nLoading Nuvex Kernel...\r\n");

    void *kernel_file = 0;
    UINTN kernel_size = 0;
    if (!read_kernel(image_handle, &kernel_file, &kernel_size))
        boot_failure(L"Required kernel image nuvex-kernel.elf is missing, unreadable, or empty.");

    uint64_t entry = 0;
    if (!load_elf(kernel_file, kernel_size, &entry))
        boot_failure(L"Kernel image is invalid, incomplete, or could not be loaded into memory.");

    nuvex_boot_info_t info = {0};
    info.magic = NUVEX_BOOT_INFO_MAGIC;
    info.boot_mode = NUVEX_BOOT_MODE_UEFI;
    info.debug_action = choice;
    if (!get_framebuffer(&info)) {
        print(L"WARNING: GOP framebuffer unavailable; panic output will use serial only.\r\n");
    }

    print(L"Kernel loaded. Exiting UEFI boot services...\r\n");
    if (!exit_services_and_enter(image_handle, entry, &info))
        boot_failure(L"UEFI could not safely transfer control to the kernel.");

    for (;;) { }
}