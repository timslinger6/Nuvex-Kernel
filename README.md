# Nuvex Kernel

Nuvex Kernel is an independent x86_64 monolithic-kernel project intended to become a reusable foundation for operating-system developers.

## Version 0.5.0 development preview

- Architecture: x86_64
- Firmware: UEFI
- Kernel image: ELF64
- Bootloader: custom UEFI application
- Kernel languages: freestanding C23, C++23, Rust no_std, Zig 0.17.1 and x86_64 Assembly
- Build tools: CMake, Ninja, Clang and LLD
- Build variants: Debug and Release
- Integrated filesystem: NuvexFS RAM prototype
- Integrated shell: Nuvex Kernel Shell 0.4.0
- Shell ABI: version 1

## Build variants

Debug build:

    powershell -ExecutionPolicy Bypass -File .\scripts\build-debug.ps1

Release build:

    powershell -ExecutionPolicy Bypass -File .\scripts\build-release.ps1

Outputs are kept separate in build-debug\esp and build-release\esp. Each contains EFI\BOOT\BOOTX64.EFI and nuvex-kernel.elf.

Debug uses the interactive diagnostic boot menu, -O0 and debug symbols. Release starts the kernel directly and uses -O2.

## Kernel programming languages (0.5.0 development)

Nuvex Kernel is expanding beyond C and Assembly while keeping a small, freestanding kernel ABI:

- **C23** is the foundation the foundation for existing kernel subsystems and drivers.
- **C++23** is enabled for freestanding kernel components. Exceptions, RTTI, thread-safe static initialization and hosted runtime dependencies are disabled. C++ components expose a small C ABI to the rest of the kernel.
- **Rust** is built as a no_std static library for x86_64-unknown-none. The first security component provides overflow-safe range validation and CRC32. Its panic handler forwards failures to the kernel panic system.
- **Zig 0.17.1** is compiled as a freestanding x86_64 object and linked into the same kernel image. Its first security component provides overflow-safe range validation and CRC32.

C++23, Rust and Zig are compiled into the same kernel image; they are not separate operating systems or user applications. The boot-time self-test checks C++ checked arithmetic, Rust and Zig range validation, and both CRC32 implementations against the standard test vector. The BIOS and UEFI QEMU tests confirm all three components initialize before the kernel shell starts.

All language components execute with kernel privileges. Rust's memory-safety guarantees do not automatically cover unsafe pointer operations or the shared C ABI, so every boundary still requires explicit validation. This is an experimental integration, not a claim that the whole kernel is memory-safe.

The build requires Clang/Clang++, CMake, Ninja, LLD, Cargo, the Rust x86_64-unknown-none target, and Zig 0.17.1. CMake searches the PATH and the standard Downloads location for Zig and rejects other compiler versions. Rust builds use Cargo offline and do not fetch dependencies.

Run the standalone Zig security tests with powershell -ExecutionPolicy Bypass -File .\scripts\test-zig.ps1. They verify range boundaries, overflow rejection, null-pointer handling and the standard CRC32 check value.
## Nuvex Kernel Shell

The shell is compiled into the kernel. It is not a separate user application. Output is mirrored to COM1 and the UEFI framebuffer console. When the framebuffer console is active, input is read from the PS/2 keyboard using a basic US Set-1 keymap; COM1 input remains available as a fallback. The Test OS desktop opens the full-screen framebuffer shell with T and returns to the desktop with exit or logout.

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

The Test OS registers osinfo and an administrator-only ospanic command. The latter tests the public TRIGGER_KERNEL_PANIC event.

### Administrator commands and sudo

Commands can be marked with NUVEX_SHELL_COMMAND_ADMIN. The shell blocks those commands unless they are invoked with sudo, for example:

    mkdir projects
    sudo mkdir projects

In this 0.5.0 preview, sudo grants one-command authorization through the shell registry. There is not yet a user database, password authentication, user mode, syscall boundary or process isolation. Kernel code still executes at kernel privilege, so this is a development permission gate, not yet Linux-equivalent root security. A real multi-user privilege system requires those foundations before it can safely grant unrestricted administrative capabilities.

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
- boot-time create/write/read/compare self-tests and a metadata/tree integrity checker exposed through the shell command sudo fsck.

Current limits: 32 nodes, names up to 31 characters, 2,048 bytes per file. Data is volatile and disappears at reboot. The RAM prototype remains separate from the new NexusFS persistent filesystem API. NexusFS disk support is under active 0.5.0 development and is not yet integrated with the shell or a storage driver. The UEFI System Partition remains FAT32 so standard UEFI firmware can load BOOTX64.EFI.

## Test OS

The small Test OS uses the custom Nuvex UEFI bootloader and the shared Nuvex Kernel subsystems. Its OS-specific kernel entry initializes the services, draws a simple desktop, registers the OS-specific osinfo shell command, and starts the kernel shell.

Run it from Ubuntu on WSL:

    cd /mnt/e/NuvexKernel/test-os
    ./run.sh

The desktop appears in the QEMU graphics window. Press T to open the full-screen Nuvex Kernel Shell; exit or logout returns to the desktop. Shell output is displayed in the framebuffer and mirrored to COM1.

## Boot protocol

The UEFI application reads the kernel ELF from its boot volume, validates the ELF64 x86_64 header and executable entry point, loads PT_LOAD segments, obtains GOP framebuffer information, captures the UEFI memory map, calls ExitBootServices, and transfers control with a Nuvex boot-information structure.

## Current limitations

This is an early development kernel, not production-ready. It currently uses a fixed physical kernel layout and assumes identity-accessible memory after ExitBootServices. Fine-grained 4 KiB virtual mapping, page protection changes, higher-half kernel layout, advanced APIC support, additional keyboard layouts, PCI device drivers, storage drivers, SMP, process isolation, user mode, secure sudo authentication, and full persistent filesystem integration remain future work.

## Source layout

- boot/uefi/ �?custom UEFI loader
- kernel/core/ �?standard kernel entry and initialization
- kernel/languages/ — C++23, shared language checks and Zig security code
- kernel/shell/ �?integrated kernel shell and command registry
- kernel/panic/ �?panic renderer
- kernel/fs/ �?integrated NuvexFS
- kernel/memory/ �?PMM, heap and initial page tables
- arch/x86_64/ �?x86_64 entry, GDT, IDT and CPU exception support
- drivers/serial/ �?COM1 serial console
- drivers/pci/ �?PCI configuration-space discovery
- drivers/pic/ �?legacy PIC interrupt controller
- drivers/timer/ �?PIT system timer
- drivers/keyboard/ �?raw keyboard scan-code input
- include/nuvex/ �?public kernel interfaces
- linker/ �?ELF linker script
- scripts/ �?Debug and Release build automation

The 0.1.0 source snapshot is preserved in backups/0.1.0-before-020.


## Panic System 2.0

The 0.4.0 panic path disables maskable interrupts immediately, prevents normal kernel execution from continuing, renders a dedicated framebuffer screen, and writes best-effort diagnostics to COM1 without waiting forever for an unresponsive serial port. A second panic while the panic handler is already active halts immediately.

Panic codes distinguish boot information, missing required files/components, memory failures, all 32 architectural CPU exception vectors, interrupt/driver failures, scheduler failures, filesystem failures, and OS-requested panics. The vector plus CPU error code are included in serial diagnostics. Before the kernel is loaded, the UEFI bootloader displays a separate BOOT FAILURE screen if the kernel image is missing, unreadable, invalid, or cannot be loaded; the kernel cannot panic before it has started. The current build does not yet provide a symbolicated stack trace or a full register dump.

### OS-triggered kernel panic event

An OS can request an immediate kernel panic through the public event API in `include/nuvex/event.h`:

    #include <nuvex/event.h>
    #include <nuvex/panic.h>

    if (!required_system_file_exists) {
        nuvex_event_trigger(TRIGGER_KERNEL_PANIC, NUVEX_PANIC_REQUIRED_FILE_MISSING,
            "REQUIRED SYSTEM FILE /SYSTEM/BOOT.CFG IS MISSING");
    }

`TRIGGER_KERNEL_PANIC` is terminal and does not return. Use it only when a required system component is missing or continuing could leave the OS in an unsafe state. Ordinary recoverable errors should be reported and handled without a panic.

The Test OS registers an `ospanic` shell command as an integration test. It is an administrator-only debug command and intentionally halts the virtual machine with the OS-requested panic code.
## Panic Screen 3.0

Panic Screen 3.0 adds a diagnostic section to the framebuffer panic display. OS- and kernel-requested panics identify their source as a kernel/OS event. CPU exceptions display the exception vector and CPU error code. Page faults additionally capture CR2, the CPU fault-address register, and display it on screen and in COM1 diagnostics.

The panic handler still stops normal execution immediately and halts the CPU. Register snapshots and a reliable stack trace are not yet included; those require a dedicated assembly exception frame and stack-unwinding support.
## Nuvex Recovery System 1.0

OS projects can enter the interactive recovery interface through the public event API:

    #include <nuvex/event.h>
    #include <nuvex/panic.h>

    nuvex_event_trigger(
        TRIGGER_PANIC_RECOVERY,
        NUVEX_PANIC_REQUIRED_FILE_MISSING,
        "A REQUIRED SYSTEM FILE IS MISSING"
    );

The recovery interface supports keyboard selection, a second report page, and a framebuffer recovery terminal in the QEMU window. Use the arrow keys to select an action, Enter to open it, and Page Up/Page Down to switch report pages. The recovery terminal accepts help, status, fs, report, games, and exit. Its three built-in minigames are `guess` (then `guess N` for a number from 1 to 20), `math` (then `answer N` for the arithmetic challenge), and `rps rock`, `rps paper`, or `rps scissors`. Game state is volatile and exists only while the recovery terminal is open. COM1 remains an additional debug output. The diagnostic percentage reports panic-context capture, not a prediction that the operating system has been repaired.

This is an early recovery interface. Repair and restore are limited to safe RAM metadata checks; the hardware test is a basic CPUID check. Kernel reinstall and OS uninstall are blocked because persistent storage and an installer are not implemented. Restart uses a legacy keyboard-controller reset request. Those entries are intentionally non-destructive placeholders. The shutdown entry halts the CPU; it is not yet an ACPI power-off implementation. No disk data is erased by this preview.
## NuvexFS host tests

Run the standalone filesystem API tests from PowerShell:

    clang -std=c17 -Wall -Wextra -Werror -I .\include .\tests\nuvexfs_host_test.c .\kernel\fs\nuvexfs.c -o .\build-release\nuvexfs_host_test.exe
    .\build-release\nuvexfs_host_test.exe

The tests cover initialization, nested directories, file reads/writes, duplicate-name rejection, invalid names, non-empty directory protection, node removal, and metadata integrity.
## Terminal scrollback

In the framebuffer shell, press Page Up to scroll backward through terminal output and Page Down to return toward the newest output. The console retains a bounded 8 KiB character history. The recovery terminal also supports Page Up and Page Down for its command history. Enter, including keypad Enter, submits recovery commands.

## NexusFS disk-format foundation (0.5.0 development)

NexusFS is the planned persistent filesystem and successor to the current volatile NuvexFS prototype. The first implementation step is now present in `include/nuvex/nexusfs_disk.h` and `kernel/fs/nexusfs_disk.c`:

- a 512-byte NexusFS v1 superblock;
- an explicit little-endian on-disk field layout;
- a CRC-32 checksum for superblock integrity;
- a block-device callback interface using volume-relative block addresses;
- format and mount validation for volume geometry and metadata bounds;
- host tests using an in-memory block device.

The disk format now includes a checksummed superblock, allocation bitmap, fixed-size inode table, root directory inode, and contiguous file-data extents. The host API supports nested directories, file creation, lookup, enumeration, reads, writes, truncation, removal, and remounting. It remains separate from the RAM-backed NuvexFS API and is not yet integrated with a storage driver or bootloader. Formatting is destructive to the selected volume; the current tests use only an in-memory mock device and never format a physical disk.

The current UEFI bootloader still loads the kernel through the UEFI Simple File System protocol. Standard UEFI firmware generally expects a FAT-formatted EFI System Partition, so removing FAT32 from the boot path requires a separate NexusFS-capable boot stage/UEFI driver or another firmware boot strategy. That work is not implemented yet.

Run the NexusFS disk-format host tests from PowerShell:

    clang -std=c17 -Wall -Wextra -Werror -I .\\include .\\tests\\nexusfs_disk_host_test.c .\\kernel\\fs\\nexusfs_disk.c -o .\\build-release\\nexusfs_disk_host_test.exe
    .\\build-release\\nexusfs_disk_host_test.exe

## Custom BIOS bootloader (0.5.0 development)

The separate legacy-BIOS path now boots the real Nuvex kernel from /BOOT/KERNEL.BIN stored in NexusFS. Stage 1 loads Stage 2 using BIOS INT 13h Extensions. Stage 2 validates the NexusFS superblock, inode checksum and file-data CRC32, locates the kernel by directory parent IDs, and loads its contiguous extent.

The BIOS image builder compiles the kernel ELF, converts it to a flat binary and packages it with a NUVEXBIN header in NexusFS. Stage 2 validates the image header, collects and normalizes the BIOS E820 memory map, reserves the kernel range, copies the kernel to 1 MiB, clears BSS, builds an initial 4 GiB identity map, enters long mode and transfers control to the 64-bit kernel entry point. The kernel reaches its serial shell in QEMU/SeaBIOS.

The raw BIOS image has no partition table and no FAT filesystem. Build it with ./boot/bios/build.ps1 and run its QEMU checks with ./scripts/test-bios-nexusfs.ps1. The checks boot the real kernel and reject corrupted kernel data, inode metadata and the superblock.

The kernel does not yet mount the persistent NexusFS volume after startup; its existing shell file commands still use the separate RAM NuvexFS prototype. A kernel-side block-device driver and runtime NexusFS mount remain future work. The existing UEFI path remains separate and still uses a FAT32 EFI System Partition.
## NexusFS persistent filesystem API (0.5.0 development)

The first usable on-disk filesystem layer is now implemented in `kernel/fs/nexusfs_disk.c`.

The version 1 volume layout is volume-relative and uses 512-byte blocks:

- LBA 0: checksummed NexusFS superblock;
- following blocks: allocation bitmap;
- following blocks: fixed-size 128-byte inode table;
- remaining blocks: file-data area.

The root directory is inode 1. Directory membership is represented by each inode's parent ID, so nested directories can be traversed without a separate directory-entry block format in this first version. Files use contiguous data-block extents. Names are limited to 63 bytes. The bitmap tracks allocated metadata and data blocks.

The public API currently supports format, mount, create file/directory, lookup, enumerate directory entries, read, replace file contents, and remove files/empty directories. Each inode has its own checksum, each file stores a CRC32 for its contents, and reads verify the complete file before returning requested data. Formatting is destructive to the selected volume. The host tests use only an in-memory mock block device and never touch a physical disk.

Current limitations: this is an early filesystem implementation, not yet crash-consistent or suitable for important data. It has no journaling, no fragmented-file extents, no storage controller driver, or partition discovery. The BIOS development loader now boots the actual kernel from NexusFS, but persistent NexusFS is not yet mounted for runtime shell file operations. The UEFI/FAT32 boot route remains unchanged.


## BIOS NexusFS kernel boot milestone

The BIOS bootloader now loads the actual Nuvex kernel from /BOOT/KERNEL.BIN in the NexusFS volume at physical LBA 32. Stage 2 validates the superblock, inode CRC32, file-data CRC32 and NUVEXBIN image header; loads the multi-block file; obtains the BIOS E820 map; creates the kernel boot-information structure; reserves the kernel image; copies and zeroes the kernel memory image; creates an initial identity map; and enters x86_64 long mode.

The kernel reaches its serial shell in QEMU with SeaBIOS. The reusable test command is ./scripts/test-bios-nexusfs.ps1. It checks the real kernel boot and rejects corrupted kernel data, inode metadata and the superblock. The raw BIOS image contains no partition table and no FAT filesystem.

Persistent NexusFS is not yet mounted by the running kernel; runtime shell file operations still use the RAM NuvexFS prototype. The UEFI/FAT32 boot route remains unchanged. No physical disk has been formatted or modified.
## Kernel CPU security hardening

The kernel now performs CPU security initialization after paging is enabled. It verifies CR0.WP (supervisor write protection), detects SMEP and SMAP support before enabling the corresponding CR4 controls, and enables EFER.NXE when the processor advertises NX support. Unsupported SMEP/SMAP features are reported and are not enabled.

Current limitation: the present 2 MiB identity-map layout does not yet set per-page NX bits. Enabling EFER.NXE prepares the processor for NX mappings but does not itself make any mapped page non-executable. Per-page NX enforcement requires the planned 4 KiB page mapping and permission-management work. QEMU's current CPU profile does not advertise SMEP or SMAP, so those protections are reported as unavailable in the current BIOS test.

## Kernel Memory Protection

The kernel now splits the 2 MiB identity-map entries covering its image into 4 KiB page tables after NX support is initialized. Linker-defined section boundaries are used to enforce read-only executable kernel text, read-only non-executable kernel data, and writable non-executable data/BSS when the CPU supports NX. CR0.WP is checked by CPU security initialization so supervisor writes respect read-only page entries. The kernel verifies representative section mappings before continuing. This is an early kernel-image protection layer; it does not yet provide user/kernel address-space isolation, guard pages, per-process mappings, or complete protection for dynamically allocated memory.
## Kernel Stack Protection

Kernel C and C++ code is compiled with strong stack-protector instrumentation using a global canary. The x86_64 entry stub seeds the canary before calling instrumented C code, preferring the CPU RDRAND instruction and falling back to a timestamp/stack-derived value when unavailable. A failed canary check enters the kernel panic path. The boot stack has a dedicated, page-aligned unmapped guard page immediately below it; the VM setup removes that identity mapping and verifies it. The fallback canary seed is not cryptographic entropy, and this single boot stack design does not yet provide per-thread stacks or per-process stack guards.
## Kernel Panic QR Status
The panic screen and the recovery screen display a high-contrast QR code on sufficiently large framebuffers. Scanning it reveals this plain-English status message:

> Your PC has stopped due to a kernel panic. An attempt is being made to repair the system.

The QR matrix is embedded in the kernel; panic rendering does not require networking, external libraries, or dynamic memory allocation. Smaller screens keep the existing text-only layout.
## NexusFS runtime integration (0.5.0 development)

The NexusFS v1 disk filesystem API is integrated into the running kernel through a bounded 256-block (128 KiB) RAM block device. Kernel initialization formats this disposable RAM volume, mounts it through the same block-device interface used by disk devices, creates /SYSTEM/VERSION.TXT, and runs a create/write/read/CRC-verify/remove self-test before the shell starts. The runtime command is registered as an administrator command:

    sudo nexusfs status
    sudo nexusfs ls
    sudo nexusfs mkdir projects
    sudo nexusfs touch notes.txt
    sudo nexusfs write 4 Hello from NexusFS
    sudo nexusfs cat 4
    sudo nexusfs rm 4

The current runtime volume is volatile and is re-formatted on every boot. This milestone proves that the persistent NexusFS implementation is usable by the live kernel and shell, but it is not yet a physical-disk mount. SATA/AHCI or NVMe block-device drivers, partition discovery, safe volume selection, and crash-consistent writes are still required before persistent user data can be stored on a real disk. The separate BIOS bootloader already reads the kernel from a NexusFS image; the UEFI path still uses its FAT32 EFI System Partition.

\n## Security and language runtime expansion (0.5.0 development)\n\nThe freestanding C kernel is now compiled as C23. The kernel has C23, C++23, Rust no_std, Zig 0.17.1 and x86_64 assembly components. Their public interfaces are declared in include/nuvex/language_abi.h and checked during kernel startup.\n\nThe C23, C++23, Rust and Zig security components now expose checked range validation, secure memory clearing, and constant-time-style byte comparison. The C++ layer also provides checked 64-bit addition; Rust and Zig retain their CRC32 implementations. Startup tests check matching and non-matching byte sequences, verify that each secure-clear routine actually zeroes its test buffer, and reject overflowing/out-of-range inputs.\n\nThe CPU security setup now reads CR4 back after attempting to enable SMEP/SMAP and fails initialization if a CPU advertises one of those protections but the control bit did not remain enabled. CR0.WP and EFER.NXE checks remain in place. These are defense-in-depth primitives, not a complete security boundary: constant-time behavior depends on compiler output and hardware, and kernel/user isolation, authenticated users, syscall validation, and a production threat model are still future work.\n