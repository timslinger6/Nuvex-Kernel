# AGENTS.md

## Project purpose

Nuvex Kernel is an experimental, freestanding x86_64 kernel project with a custom UEFI bootloader. It is intended to become a reusable kernel foundation for operating-system projects.

This repository is not a production-ready operating system. Do not describe experimental or untested functionality as stable.

## Project structure

- `arch/x86_64/`: CPU-specific code, entry assembly, descriptors, and interrupt handling.
- `boot/uefi/`: custom UEFI bootloader and minimal UEFI declarations.
- `drivers/`: low-level hardware drivers.
- `include/nuvex/`: public kernel headers and subsystem interfaces.
- `kernel/`: kernel core, memory management, filesystem prototype, console, panic handling, and shell.
- `linker/`: kernel linker script.
- `scripts/`: Debug and Release build scripts.
- `test-os/`: separate graphical test OS target using the Nuvex UEFI bootloader and shared kernel subsystems.

## Coding rules

- Keep kernel code freestanding. Do not introduce hosted operating-system dependencies or assume a C standard library is available.
- Preserve the x86_64 UEFI boot path and the documented boot-information structure unless a deliberate protocol change is being made.
- Use fixed-width integer types and explicit bounds checks for memory, file, framebuffer, and device operations.
- Validate pointers, lengths, arithmetic overflow, and hardware-provided values before using them.
- Keep hardware I/O isolated in architecture or driver code where practical.
- Do not silently ignore failures from memory allocation, initialization, or device operations. Return an error or use the established kernel panic path where appropriate.
- Keep Debug and Release behavior intentionally separate. Debug-only diagnostics must not accidentally leak into Release builds.
- Keep all user-facing boot-menu, shell, and diagnostic strings in English.
- Do not add passwords, access tokens, private keys, or other secrets to source files or logs.
- Do not introduce unsafe disk-writing, partitioning, firmware-flashing, or destructive host commands into build or test scripts.
- Avoid unnecessary dependencies. Explain and justify any new compiler, linker, build, or runtime dependency.
- Keep changes focused and preserve existing project naming and directory conventions.

## Build and validation

Run these commands from the repository root on Windows PowerShell:

```powershell
.\scripts\build-debug.ps1
.\scripts\build-release.ps1
.\test-os\build.ps1
```

A successful compile is not proof that the kernel boots or that hardware input works. When changing boot, memory, interrupt, keyboard, framebuffer, or filesystem code, run the relevant QEMU test when available and clearly report what was and was not tested.

Do not claim a test passed unless its command completed successfully and its output confirms success. If a test cannot be run, state that explicitly.

## Change workflow

1. Inspect the existing implementation and its callers before changing interfaces.
2. Make the smallest coherent change that solves the task.
3. Update headers, build configuration, scripts, and documentation when the change requires it.
4. Build Debug and Release. Build the Test OS when shared kernel code or its target is affected.
5. Review the final diff for unrelated edits, generated files, secrets, and accidental build artifacts.
6. Summarize changed files, behavior, validation performed, and known limitations.

## Compatibility and stability

Nuvex Kernel is currently an early development project. Public interfaces, boot protocol details, filesystem structures, and driver APIs may change. Do not promise ABI stability unless the maintainers explicitly establish it in documentation.

## Contributions

Do not merge or publish changes automatically. Prepare changes for maintainer review. The repository owner decides which changes are accepted and released.
