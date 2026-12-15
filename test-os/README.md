# Nuvex Test OS

Nuvex Test OS is a minimal UEFI-bootable desktop preview built on the shared Nuvex Kernel 0.3.0 subsystems.

This is a separate test operating-system target. It reuses the Nuvex UEFI bootloader and the kernel memory manager, virtual-memory bootstrap, interrupt handling, PCI discovery, timer, panic handling, NuvexFS, and integrated shell. Its OS-specific kernel entry initializes these services, draws the desktop, registers one OS-owned shell command, and starts the shell.

## Current preview

The system boots through the custom Nuvex UEFI bootloader, loads the kernel ELF, exits UEFI boot services, initializes kernel services, and draws a static desktop through the UEFI GOP framebuffer.

The kernel shell is rendered in the framebuffer console and mirrored to COM1. In QEMU, the desktop and shell appear in the graphics window; keyboard input uses the basic US Set-1 keymap. COM1 remains available as a serial fallback.

The shell has 100 built-in commands. The Test OS also registers an additional osinfo command through the public Nuvex Shell ABI 1, demonstrating how an OS project can extend the command registry without modifying the built-in shell source.

The desktop is still a static preview: there is no mouse interaction, window manager, graphical terminal, application launcher, or persistent disk filesystem yet. The keyboard driver queues scan codes and translates a basic US Set-1 keymap for shell input.

## Build

Run this from Windows PowerShell:

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File E:\NuvexKernel\test-os\build.ps1

The boot files are generated in:

- test-os/build/esp/EFI/BOOT/BOOTX64.EFI
- test-os/build/esp/nuvex-kernel.elf

## Run in QEMU

From Ubuntu WSL:

    cd /mnt/e/NuvexKernel/test-os
    ./run.sh

The script builds the Test OS, creates a fresh writable OVMF variable store, and starts QEMU with UEFI firmware. It uses a temporary FAT directory as the virtual EFI boot drive; it does not format or modify a physical disk or USB drive.

Useful shell commands to try:

    help
    version
    mem
    ls
    osinfo
    sudo mkdir projects
    sudo touch notes
    sudo write 3 hello
    cat 3

Node IDs are assigned by NuvexFS when files and directories are created. Use ls to see the actual IDs before running cat, write, or rm.

## Administrator command model

Commands marked with NUVEX_SHELL_COMMAND_ADMIN require the sudo prefix. In this development preview, sudo is a one-command shell authorization gate. It does not yet authenticate passwords or provide Linux-equivalent root security because user mode, processes, syscalls, and a user database are not implemented.

Close the QEMU window to stop the virtual machine.

