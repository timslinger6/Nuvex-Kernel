#include <stdint.h>
#include <nuvex/boot_info.h>
#include <nuvex/descriptors.h>
#include <nuvex/cpu_info.h>
#include <nuvex/pci.h>
#include <nuvex/interrupts.h>
#include <nuvex/timer.h>
#include <nuvex/vm.h>
#include <nuvex/memory.h>
#include <nuvex/nuvexfs.h>
#include <nuvex/panic.h>
#include <nuvex/serial.h>
#include <nuvex/shell.h>
#include "desktop.h"

_Noreturn void nuvex_cpu_halt(void);

static void initialize_test_filesystem(void)
{
    static const char contents[] = "Nuvex Test OS";
    char readback[sizeof(contents)];
    uint32_t directory_id = 0, file_id = 0, bytes_read = 0;
    if (nuvexfs_init() != NUVEXFS_OK ||
        nuvexfs_create(NUVEXFS_ROOT_ID, "system", NUVEXFS_NODE_DIRECTORY, &directory_id) != NUVEXFS_OK ||
        nuvexfs_create(directory_id, "os.txt", NUVEXFS_NODE_FILE, &file_id) != NUVEXFS_OK ||
        nuvexfs_write(file_id, 0, contents, (uint32_t)sizeof(contents)) != NUVEXFS_OK ||
        nuvexfs_read(file_id, 0, readback, (uint32_t)sizeof(readback), &bytes_read) != NUVEXFS_OK ||
        bytes_read != sizeof(contents))
        nuvex_panic("TEST OS FILESYSTEM SELF-TEST FAILED");
    for (uint32_t i = 0; i < sizeof(contents); ++i)
        if (contents[i] != readback[i]) nuvex_panic("TEST OS FILESYSTEM DATA VERIFICATION FAILED");
    nuvex_serial_write("NuvexFS: Test OS RAM filesystem ready.\n");
}

static int test_os_command_handler(int argc, const char *const argv[], void *context)
{
    (void)argc;
    (void)argv;
    (void)context;
    nuvex_shell_write_line("Custom Test OS command registered through Nuvex Shell ABI 1.");
    return 0;
}

_Noreturn void nuvex_kernel_main(const nuvex_boot_info_t *boot_info)
{
    nuvex_serial_initialize();
    nuvex_descriptors_initialize();
    nuvex_cpu_info_initialize();
    nuvex_serial_write("\nNUVEX TEST OS / KERNEL 0.3.0\nBoot mode: UEFI x86_64\nInitializing kernel services...\n");
    if (boot_info == 0) nuvex_panic("BOOT INFORMATION POINTER IS NULL");
    if (boot_info->magic != NUVEX_BOOT_INFO_MAGIC) nuvex_panic("INVALID BOOT INFORMATION SIGNATURE");
    nuvex_panic_set_framebuffer(boot_info->framebuffer_address, boot_info->framebuffer_size,
        boot_info->framebuffer_width, boot_info->framebuffer_height, boot_info->framebuffer_pitch,
        boot_info->framebuffer_pixel_format);
    if (!nuvex_memory_initialize(boot_info->memory_map_address, boot_info->memory_map_size,
        boot_info->memory_map_descriptor_size))
        nuvex_panic("PHYSICAL MEMORY OR HEAP INITIALIZATION FAILED");
    if (!nuvex_vm_initialize(boot_info->framebuffer_address, boot_info->framebuffer_size))
        nuvex_panic("VIRTUAL MEMORY INITIALIZATION FAILED");
    nuvex_pci_initialize();
    initialize_test_filesystem();
    nuvex_interrupts_initialize();
    nuvex_timer_wait_for_ticks(3U);
    if (!nuvex_testos_draw_desktop(boot_info)) nuvex_panic("TEST OS DESKTOP INITIALIZATION FAILED");
    nuvex_serial_write("Nuvex Test OS: Desktop rendered successfully.\n");
    nuvex_shell_initialize();
    if (nuvex_shell_command_count() != NUVEX_SHELL_BUILTIN_COUNT)
        nuvex_panic("SHELL BUILT-IN REGISTRATION SELF-TEST FAILED");
    static const nuvex_shell_command_t os_command = {
        "osinfo", "Show Nuvex Test OS information", 0U, test_os_command_handler, 0
    };
    if (nuvex_shell_register_command(&os_command) != NUVEX_SHELL_OK)
        nuvex_panic("TEST OS SHELL COMMAND REGISTRATION FAILED");
    nuvex_shell_run();
}
