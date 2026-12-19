# Nuvex Test OS

Nuvex Test OS is a minimal UEFI-bootable desktop preview built on the shared Nuvex Kernel 0.5.0 subsystems.

This is a separate test operating-system target. It reuses the Nuvex UEFI bootloader and the kernel memory manager, virtual-memory bootstrap, interrupt handling, PCI discovery, timer, panic handling, NuvexFS, and integrated shell. Its OS-specific kernel entry initializes these services, draws the desktop, registers OS-owned shell commands, and starts the shell.

## Current preview

The system boots through the custom Nuvex UEFI bootloader, loads the kernel ELF, exits UEFI boot services, initializes kernel services, and draws a static desktop through the UEFI GOP framebuffer.

The desktop is displayed in the QEMU graphics window. Press T to open Nuvex Kernel Shell 0.5.0; type commands with the QEMU keyboard. The shell output is rendered in the framebuffer and mirrored to COM1. Use exit or logout to return to the desktop. COM1 remains available as a serial fallback.

The shell has 100 built-in commands. The Test OS registers osinfo through the public Nuvex Shell ABI 1 and ospanic as an administrator-only integration test for the public TRIGGER_KERNEL_PANIC event.

The desktop is still a static preview: there is no mouse interaction, window manager, draggable terminal window, application launcher, or persistent disk filesystem yet. The T key opens a full-screen framebuffer terminal. The keyboard driver queues scan codes and translates a basic US Set-1 keymap for shell input.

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
    sudo ospanic

The ospanic command intentionally triggers a terminal kernel panic inside QEMU. It is an administrator-only diagnostic test. Restart the virtual machine after using it.

Node IDs are assigned by NuvexFS when files and directories are created. Use ls to see the actual IDs before running cat, write, or rm.

## Administrator command model

Commands marked with NUVEX_SHELL_COMMAND_ADMIN require the sudo prefix. In this development preview, sudo is a one-command shell authorization gate. It does not yet authenticate passwords or provide Linux-equivalent root security because user mode, processes, syscalls, and a user database are not implemented.

Close the QEMU window to stop the virtual machine.

## Nuvex Recovery System 1.0

OS developers can enter recovery with nuvex_event_trigger(TRIGGER_PANIC_RECOVERY, panic_code, reason). The recovery menu supports keyboard navigation, the full panic report, a COM1 serial recovery terminal (help, status, fs, report, exit), NuvexFS root checks, a CPUID hardware diagnostic, CPU halt, and a keyboard-controller restart request.

The filesystem is currently volatile RAM-only. Repair actions validate the NuvexFS root and metadata; they cannot repair persistent disk files. Restore requires a checkpoint, which is not implemented. Kernel reinstall and OS uninstall are deliberately blocked because this preview has no storage driver, partition manager, or installer. Shutdown halts the CPU; ACPI power-off is not implemented. These unavailable disk operations never erase data.
### Terminal scrolling

In Nuvex Kernel Shell, use Page Up to scroll backward through output and Page Down to return to the newest output. The recovery terminal supports the same keys for its command history. Main Enter and keypad Enter submit recovery commands; Escape returns to the recovery menu.
