#include <nuvex/boot_info.h>
#include <nuvex/console.h>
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

#ifndef NUVEX_DEBUG_BUILD
#define NUVEX_DEBUG_BUILD 0
#endif

_Noreturn void nuvex_cpu_halt(void);

#if NUVEX_DEBUG_BUILD
static void serial_write_u64(uint64_t value)
{
    char digits[21];
    uint32_t count=0;
    if (value==0) { nuvex_serial_write("0"); return; }
    while (value!=0 && count<sizeof(digits)) {
        digits[count++]=(char)('0'+(value%10U));
        value/=10U;
    }
    while (count!=0) nuvex_serial_write_char(digits[--count]);
}

static void test_serial(const nuvex_boot_info_t *info)
{
    nuvex_serial_write("SERIAL TEST: COM1 initialized successfully.\nSERIAL TEST: Boot information received.\nSERIAL TEST: Debug action = ");
    serial_write_u64(info->debug_action);
    nuvex_serial_write("\nSERIAL TEST: PASS\n");
    nuvex_cpu_halt();
}

static void test_memory_map(const nuvex_boot_info_t *info)
{
    nuvex_serial_write("MEMORY MAP TEST\nDescriptor size: ");
    serial_write_u64(info->memory_map_descriptor_size);
    nuvex_serial_write(" bytes\nMemory map size: ");
    serial_write_u64(info->memory_map_size);
    nuvex_serial_write(" bytes\nMemory descriptors: ");
    if (info->memory_map_descriptor_size==0 || info->memory_map_address==0 ||
        info->memory_map_size%info->memory_map_descriptor_size!=0)
        nuvex_panic_raise(NUVEX_PANIC_BOOT_INFO_INVALID,"MEMORY MAP TEST FAILED: INVALID MEMORY MAP");
    serial_write_u64(info->memory_map_size/info->memory_map_descriptor_size);
    nuvex_serial_write("\nMEMORY MAP TEST: PASS\n");
    nuvex_cpu_halt();
}
#endif

static void initialize_filesystem(void)
{
    static const char contents[]="Nuvex Kernel 0.4.0";
    char readback[sizeof(contents)];
    uint32_t directory_id=0,file_id=0,bytes_read=0;
    if (nuvexfs_init()!=NUVEXFS_OK ||
        nuvexfs_create(NUVEXFS_ROOT_ID,"system",NUVEXFS_NODE_DIRECTORY,&directory_id)!=NUVEXFS_OK ||
        nuvexfs_create(directory_id,"version.txt",NUVEXFS_NODE_FILE,&file_id)!=NUVEXFS_OK ||
        nuvexfs_write(file_id,0,contents,(uint32_t)sizeof(contents))!=NUVEXFS_OK ||
        nuvexfs_read(file_id,0,readback,(uint32_t)sizeof(readback),&bytes_read)!=NUVEXFS_OK ||
        bytes_read!=sizeof(contents))
        nuvex_panic_raise(NUVEX_PANIC_FILESYSTEM_INIT_FAILED,"NUVEXFS INITIALIZATION OR SELF-TEST FAILED");
    for (uint32_t i=0;i<sizeof(contents);++i)
        if (contents[i]!=readback[i])
            nuvex_panic_raise(NUVEX_PANIC_FILESYSTEM_CORRUPTION,"NUVEXFS DATA VERIFICATION FAILED");
    nuvex_serial_write("NuvexFS: RAM filesystem initialized.\nNuvexFS: Directory and file operations passed.\n");
}

_Noreturn void nuvex_kernel_main(const nuvex_boot_info_t *boot_info)
{
    nuvex_serial_initialize();
    nuvex_descriptors_initialize();
    nuvex_cpu_info_initialize();
#if NUVEX_DEBUG_BUILD
    nuvex_serial_write("\nNUVEX KERNEL 0.4.0 DEBUG BUILD\n");
#else
    nuvex_serial_write("\nNUVEX KERNEL 0.4.0 RELEASE BUILD\n");
#endif
    nuvex_serial_write("Architecture: x86_64\nKernel core initialized.\n");
    if (boot_info==0)
        nuvex_panic_raise(NUVEX_PANIC_BOOT_INFO_INVALID,"REQUIRED BOOT INFORMATION STRUCTURE IS MISSING");
    if (boot_info->magic!=NUVEX_BOOT_INFO_MAGIC)
        nuvex_panic_raise(NUVEX_PANIC_BOOT_INFO_INVALID,"BOOT INFORMATION SIGNATURE IS INVALID");
    nuvex_panic_set_framebuffer(boot_info->framebuffer_address,boot_info->framebuffer_size,
        boot_info->framebuffer_width,boot_info->framebuffer_height,boot_info->framebuffer_pitch,
        boot_info->framebuffer_pixel_format);
    nuvex_serial_write("Boot information validated.\nUEFI framebuffer received.\n");
    if (!nuvex_memory_initialize(boot_info->memory_map_address,boot_info->memory_map_size,
        boot_info->memory_map_descriptor_size))
        nuvex_panic_raise(NUVEX_PANIC_MEMORY_MANAGER_FAILED,"PHYSICAL MEMORY MANAGER OR KERNEL HEAP INITIALIZATION FAILED");
    if (!nuvex_vm_initialize(boot_info->framebuffer_address,boot_info->framebuffer_size))
        nuvex_panic_raise(NUVEX_PANIC_MEMORY_MANAGER_FAILED,"VIRTUAL MEMORY INITIALIZATION FAILED");
    if (nuvex_console_initialize(boot_info))
        nuvex_serial_write("Framebuffer console initialized. Keyboard input enabled.\n");
    else
        nuvex_serial_write("Framebuffer console unavailable; using serial input.\n");
    nuvex_pci_initialize();
    initialize_filesystem();
#if NUVEX_DEBUG_BUILD
    switch (boot_info->debug_action) {
        case NUVEX_DEBUG_PANIC: nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL,"DEBUG TEST: MANUALLY TRIGGERED KERNEL PANIC");
        case NUVEX_DEBUG_PANIC_LONG: nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL,"DEBUG TEST: LONG PANIC MESSAGE USED TO VERIFY TEXT WRAPPING AND SCREEN BOUNDARIES");
        case NUVEX_DEBUG_SERIAL: test_serial(boot_info);
        case NUVEX_DEBUG_FRAMEBUFFER: nuvex_panic_raise(NUVEX_PANIC_KERNEL_INTERNAL,"FRAMEBUFFER TEST: GRAPHICS OUTPUT IS OPERATIONAL");
        case NUVEX_DEBUG_MEMORY_MAP: test_memory_map(boot_info);
        case NUVEX_DEBUG_HALT: nuvex_serial_write("CPU HALT TEST: PASS. No panic screen is expected.\n"); nuvex_cpu_halt();
        case NUVEX_DEBUG_EXCEPTION:
            nuvex_serial_write("EXCEPTION TEST: Triggering divide error exception.\n");
            __asm__ volatile ("xor %%edx, %%edx; xor %%eax, %%eax; xor %%ecx, %%ecx; div %%ecx" ::: "rax","rdx","rcx");
            break;
        case NUVEX_DEBUG_INTERRUPTS:
            nuvex_interrupts_initialize();
            nuvex_timer_wait_for_ticks(5U);
            nuvex_serial_write("IRQ TEST: Timer interrupts received successfully.\n");
            nuvex_cpu_halt();
        case NUVEX_DEBUG_NORMAL: default: break;
    }
#endif
    nuvex_interrupts_initialize();
    nuvex_timer_wait_for_ticks(5U);
    nuvex_serial_write("PIT: Timer tick self-test passed.\n");
    nuvex_console_clear();
    nuvex_shell_initialize();
    nuvex_shell_run();
    nuvex_cpu_halt();
}
