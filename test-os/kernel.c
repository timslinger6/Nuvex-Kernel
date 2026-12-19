#include <stdint.h>
#include <nuvex/boot_info.h>
#include <nuvex/descriptors.h>
#include <nuvex/cpu_info.h>
#include <nuvex/pci.h>
#include <nuvex/interrupts.h>
#include <nuvex/language_abi.h>
#include <nuvex/timer.h>
#include <nuvex/vm.h>
#include <nuvex/memory.h>
#include <nuvex/nuvexfs.h>
#include <nuvex/panic.h>
#include <nuvex/event.h>
#include <nuvex/serial.h>
#include <nuvex/shell.h>
#include "desktop.h"

_Noreturn void nuvex_cpu_halt(void);

static void initialize_test_filesystem(void)
{
    static const char contents[]="Nuvex Test OS";
    char readback[sizeof(contents)];
    uint32_t directory_id=0,file_id=0,bytes_read=0;
    if (nuvexfs_init()!=NUVEXFS_OK ||
        nuvexfs_create(NUVEXFS_ROOT_ID,"system",NUVEXFS_NODE_DIRECTORY,&directory_id)!=NUVEXFS_OK ||
        nuvexfs_create(directory_id,"os.txt",NUVEXFS_NODE_FILE,&file_id)!=NUVEXFS_OK ||
        nuvexfs_write(file_id,0,contents,(uint32_t)sizeof(contents))!=NUVEXFS_OK ||
        nuvexfs_read(file_id,0,readback,(uint32_t)sizeof(readback),&bytes_read)!=NUVEXFS_OK ||
        bytes_read!=sizeof(contents))
        nuvex_panic_raise(NUVEX_PANIC_FILESYSTEM_INIT_FAILED,"TEST OS FILESYSTEM SELF-TEST FAILED");
    for (uint32_t i=0;i<sizeof(contents);++i)
        if (contents[i]!=readback[i])
            nuvex_panic_raise(NUVEX_PANIC_FILESYSTEM_CORRUPTION,"TEST OS FILESYSTEM DATA VERIFICATION FAILED");
    uint32_t active_nodes=0;
    if (nuvexfs_check(&active_nodes)!=NUVEXFS_OK || active_nodes!=3U)
        nuvex_panic_raise(NUVEX_PANIC_FILESYSTEM_CORRUPTION,"TEST OS NUVEXFS INTEGRITY CHECK FAILED");
    nuvex_serial_write("NuvexFS: Test OS RAM filesystem ready.\n");
}

static int test_os_command_handler(int argc,const char *const argv[],void *context)
{
    (void)argc; (void)argv; (void)context;
    nuvex_shell_write_line("Custom Test OS command registered through Nuvex Shell ABI 1.");
    return 0;
}

static int test_os_panic_command(int argc,const char *const argv[],void *context)
{
    (void)argc; (void)argv; (void)context;
    nuvex_event_trigger(TRIGGER_KERNEL_PANIC,NUVEX_PANIC_OS_REQUESTED,
        "TEST OS REQUESTED PANIC THROUGH THE PUBLIC EVENT API");
}

static int test_os_recovery_command(int argc,const char *const argv[],void *context)
{
    (void)argc; (void)argv; (void)context;
    nuvex_event_trigger(TRIGGER_PANIC_RECOVERY,NUVEX_PANIC_OS_REQUESTED,
        "TEST OS REQUESTED PANIC RECOVERY THROUGH THE PUBLIC EVENT API");
}
_Noreturn void nuvex_kernel_main(const nuvex_boot_info_t *boot_info)
{
    nuvex_serial_initialize();
    nuvex_descriptors_initialize();
    nuvex_cpu_info_initialize();
    nuvex_serial_write("\nNUVEX TEST OS / KERNEL 0.5.0\nBoot mode: UEFI x86_64\nInitializing kernel services...\n");
    if (boot_info==0)
        nuvex_panic_raise(NUVEX_PANIC_BOOT_INFO_INVALID,"TEST OS REQUIRED BOOT INFORMATION IS MISSING");
    if (boot_info->magic!=NUVEX_BOOT_INFO_MAGIC)
        nuvex_panic_raise(NUVEX_PANIC_BOOT_INFO_INVALID,"TEST OS BOOT INFORMATION SIGNATURE IS INVALID");
    nuvex_panic_set_framebuffer(boot_info->framebuffer_address,boot_info->framebuffer_size,
        boot_info->framebuffer_width,boot_info->framebuffer_height,boot_info->framebuffer_pitch,
        boot_info->framebuffer_pixel_format);
    if (!nuvex_memory_initialize(boot_info->memory_map_address,boot_info->memory_map_size,
        boot_info->memory_map_descriptor_size))
        nuvex_panic_raise(NUVEX_PANIC_MEMORY_MANAGER_FAILED,"TEST OS MEMORY INITIALIZATION FAILED");
    if (!nuvex_vm_initialize(boot_info->framebuffer_address,boot_info->framebuffer_size))
        nuvex_panic_raise(NUVEX_PANIC_MEMORY_MANAGER_FAILED,"TEST OS VIRTUAL MEMORY INITIALIZATION FAILED");
    nuvex_pci_initialize();
    nuvex_language_runtimes_initialize();
    initialize_test_filesystem();
    nuvex_interrupts_initialize();
    nuvex_timer_wait_for_ticks(3U);
    if (!nuvex_testos_draw_desktop(boot_info))
        nuvex_panic_raise(NUVEX_PANIC_REQUIRED_COMPONENT_MISSING,"TEST OS DESKTOP INITIALIZATION FAILED");
    nuvex_serial_write("Nuvex Test OS: Desktop rendered successfully.\n");
    nuvex_shell_initialize();
    if (nuvex_shell_command_count()!=NUVEX_SHELL_BUILTIN_COUNT)
        nuvex_panic_raise(NUVEX_PANIC_REQUIRED_COMPONENT_MISSING,"SHELL BUILT-IN REGISTRATION SELF-TEST FAILED");
    static const nuvex_shell_command_t os_command={
        "osinfo","Show Nuvex Test OS information",0U,test_os_command_handler,0
    };
    static const nuvex_shell_command_t panic_command={
        "ospanic","Trigger the kernel panic event (debug test)",NUVEX_SHELL_COMMAND_ADMIN,test_os_panic_command,0
    };
    static const nuvex_shell_command_t recovery_command={
        "osrecovery","Open Nuvex Recovery System 1.0",NUVEX_SHELL_COMMAND_ADMIN,test_os_recovery_command,0
    };
    if (nuvex_shell_register_command(&os_command)!=NUVEX_SHELL_OK ||
        nuvex_shell_register_command(&panic_command)!=NUVEX_SHELL_OK ||
        nuvex_shell_register_command(&recovery_command)!=NUVEX_SHELL_OK)
        nuvex_panic_raise(NUVEX_PANIC_REQUIRED_COMPONENT_MISSING,"TEST OS SHELL COMMAND REGISTRATION FAILED");
    nuvex_testos_desktop_loop(boot_info);
    nuvex_cpu_halt();
}
