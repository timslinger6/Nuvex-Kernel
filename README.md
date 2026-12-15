# Nuvex Kernel

Nuvex Kernel is an independent x86_64 monolithic-kernel project intended to become a reusable foundation for operating-system developers.

## Version 0.3.0 development preview

- Architecture: x86_64
- Firmware: UEFI
- Kernel image: ELF64
- Bootloader: custom UEFI application
- Kernel languages: freestanding C and x86_64 Assembly
- Build tools: CMake, Ninja, Clang and LLD
- Build variants: Debug and Release
- Integrated filesystem: NuvexFS RAM prototype
- Integrated shell: Nuvex Kernel Shell 0.3.0
- Shell ABI: version 1

## Build variants

Debug build:

    powershell -ExecutionPolicy Bypass -File .\scripts\build-debug.ps1

Release build:

    powershell -ExecutionPolicy Bypass -File .\scripts\build-release.ps1

Outputs are kept separate in build-debug\esp and build-release\esp. Each contains EFI\BOOT\BOOTX64.EFI and nuvex-kernel.elf.

Debug uses the interactive diagnostic boot menu, -O0 and debug symbols. Release starts the kernel directly and uses -O2.

## Nuvex Kernel Shell 0.3.0

The shell is compiled into the kernel. It is not a separate user application. Output is mirrored to COM1 and the UEFI framebuffer console. When the framebuffer console is active, input is read from the PS/2 keyboard using a basic US Set-1 keymap; COM1 input remains available as a fallback.

The built-in registry contains 100 command names. Core commands currently implemented include:

- help, helpall, commands, clear, version, version-info
- uptime, date, uptime-ms, tick, timer, sleep
- cpu, uname, arch, kernel, abi, bootmode, debug
- mem, memory, pmm, pages, free, heap, top, vm
- pci, lspci, devices, drivers, lsdev
- fs, fsinfo, ls, cat, mkdir, touch, write, rm, pwd
- echo, whoami, id, shell, about, status, sysinfo
- keyboard, serial, framebuffer, bootinfo, irq, mount
- sudo, permissions, test, alloc, pmm-test, heap-test, panic, halt

The command catalog also includes entries for services that are not implemented yet, such as process management, persistent disks, partitioning, user accounts, RTC, power management, aliases and shell scripts. Those entries report their current preview status rather than pretending those subsystems already exist.

### Adding commands from an OS project

OS developers can register their own command handlers after calling nuvex_shell_initialize() and before nuvex_shell_run(). The public interface is in include/nuvex/shell.h.

Example:

    static int my_command(int argc, const char *const argv[], void *context)
    {
        (void)argc;
        (void)argv;
        (void)context;
        nuvex_shell_write_line("Hello from my OS!");
        return 0;
    }

    static const nuvex_shell_command_t command = {
        "hello", "Print a greeting", 0U, my_command, 0
    };

    nuvex_shell_register_command(&command);

The registry supports 128 commands in total: 100 built-ins and up to 28 additional OS commands in this version. Names and descriptions are copied into the registry. Duplicate names are rejected.

The Test OS registers an extra command named osinfo during startup as an integration test of the public Shell ABI.

### Administrator commands and sudo

Commands can be marked with NUVEX_SHELL_COMMAND_ADMIN. The shell blocks those commands unless they are invoked with sudo, for example:

    mkdir projects
    sudo mkdir projects

In this 0.3.0 preview, sudo grants one-command authorization through the shell registry. There is not yet a user database, password authentication, user mode, syscall boundary or process isolation. Kernel code still executes at kernel privilege, so this is a development permission gate, not yet Linux-equivalent root security. A real multi-user privilege system requires those foundations before it can safely grant unrestricted administrative capabilities.

## Memory management

The memory subsystem currently includes:
- a physical page manager (PMM) initialized from UEFI conventional-memory descriptors;
- an initial 32 GiB identity-mapped virtual address space using 2 MiB pages;
- a dedicated page-table hierarchy allocated through the PMM and loaded into CR3;
- framebuffer identity mappings marked uncached;
- a page-table read/write self-test after the CR3 switch;
- 4 KiB page allocation and release;
- a 32 GiB physical-address tracking ceiling with managed-page validation;
- a 256 KiB statically reserved kernel heap;
- a kernel GDT with 64-bit code and data segments;
- a 256-entry IDT with all 32 architectural CPU exception vectors installed;
- exception stubs that normalize error-code handling and report vector/error details over COM1;
- CPUID vendor, model and CPU-feature discovery;
- read-only PCI configuration-space enumeration, reporting up to 32 devices;
- remapped legacy 8259 PIC with IRQ0 and IRQ1 enabled;
- PIT timer configured at 100 Hz with a verified tick counter;
- IRQ stubs for all 16 legacy PIC lines;
- keyboard IRQ handling with a 256-entry scan-code queue and basic US-layout ASCII translation;
- 16-byte aligned heap allocations, free, and adjacent-block coalescing;
- boot-time page and heap allocate/free self-tests.

The current VM bootstrap identity-maps the first 32 GiB with writable 2 MiB pages. It is not yet a full virtual-memory manager: fine-grained 4 KiB mapping/unmapping, protection changes, address-space isolation, and a higher-half kernel layout are still future work. The keyboard driver currently queues raw scan codes; key translation and graphical terminal input remain future work.

## NuvexFS

NuvexFS is compiled directly into the kernel. It is not a separate application and is not intended as a general-purpose filesystem for other operating systems.

The current implementation is a bounded RAM-backed filesystem prototype. It provides:
- root and nested directories;
- file creation, removal, reads and writes;
- node metadata;
- validation for duplicate entries, invalid names, capacity limits and non-empty directories;
- boot-time create/write/read/compare self-tests.

Current limits: 32 nodes, names up to 31 characters, 2,048 bytes per file. Data is volatile and disappears at reboot. There is no block-device driver, persistent allocation map, disk superblock, or on-disk mount support yet. The UEFI System Partition remains FAT32 so standard UEFI firmware can load BOOTX64.EFI.

## Test OS

The small Test OS uses the custom Nuvex UEFI bootloader and the shared Nuvex Kernel subsystems. Its OS-specific kernel entry initializes the services, draws a simple desktop, registers the OS-specific osinfo shell command, and starts the kernel shell.

Run it from Ubuntu on WSL:

    cd /mnt/e/NuvexKernel/test-os
    ./run.sh

The desktop appears in the QEMU graphics window. The shell is displayed in the framebuffer console and mirrored to the COM1 serial terminal. Keyboard input uses the basic US Set-1 keymap when the framebuffer console is active.

## Boot protocol

The UEFI application reads the kernel ELF from its boot volume, validates the ELF64 x86_64 header and executable entry point, loads PT_LOAD segments, obtains GOP framebuffer information, captures the UEFI memory map, calls ExitBootServices, and transfers control with a Nuvex boot-information structure.

## Current limitations

This is an early development kernel, not production-ready. It currently uses a fixed physical kernel layout and assumes identity-accessible memory after ExitBootServices. Fine-grained 4 KiB virtual mapping, page protection changes, higher-half kernel layout, advanced APIC support, additional keyboard layouts, PCI device drivers, storage drivers, SMP, process isolation, user mode, secure sudo authentication, and persistent filesystem support remain future work.

## Source layout

- boot/uefi/ 鈥?custom UEFI loader
- kernel/core/ 鈥?standard kernel entry and initialization
- kernel/shell/ 鈥?integrated kernel shell and command registry
- kernel/panic/ 鈥?panic renderer
- kernel/fs/ 鈥?integrated NuvexFS
- kernel/memory/ 鈥?PMM, heap and initial page tables
- arch/x86_64/ 鈥?x86_64 entry, GDT, IDT and CPU exception support
- drivers/serial/ 鈥?COM1 serial console
- drivers/pci/ 鈥?PCI configuration-space discovery
- drivers/pic/ 鈥?legacy PIC interrupt controller
- drivers/timer/ 鈥?PIT system timer
- drivers/keyboard/ 鈥?raw keyboard scan-code input
- include/nuvex/ 鈥?public kernel interfaces
- linker/ 鈥?ELF linker script
- scripts/ 鈥?Debug and Release build automation

The 0.1.0 source snapshot is preserved in backups/0.1.0-before-020.

