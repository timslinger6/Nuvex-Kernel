# Nuvex BIOS Bootloader (0.5.0 development)

This is the independent legacy-BIOS boot path for Nuvex Kernel. The raw disk image has no partition table and no FAT filesystem. Stage 1 and Stage 2 use BIOS INT 13h Extensions to access the disk.

## Current boot path

- Stage 1 is a 512-byte boot sector with the 0xAA55 signature.
- Stage 1 loads 24 sectors (12 KiB) of Stage 2.
- Stage 2 reads and validates the NexusFS v1 superblock at physical LBA 32.
- Stage 2 reads the inode table and searches by parent ID and name for /BOOT/KERNEL.BIN.
- The image builder compiles the actual Nuvex kernel ELF, converts it to a flat binary, and stores a 40-byte NUVEXBIN header plus the kernel bytes in that NexusFS file.
- Stage 2 validates the inode CRC32, the complete file-data CRC32, the image header, the load address and the memory-size bounds.
- Stage 2 loads the file in BIOS EDD chunks of up to 64 blocks.
- Stage 2 collects the BIOS E820 memory map and converts usable ranges into the 40-byte descriptor format expected by the kernel.
- Stage 2 reserves the kernel image, initializes boot information, copies the kernel to 0x100000, clears its BSS, builds an initial 4 GiB identity map, enables long mode and jumps to the kernel entry point.
- The kernel initializes its GDT, IDT, CPU information, PMM, heap, virtual memory, PCI discovery, timer, and the freestanding C++23, Rust and Zig components before entering the serial shell.

The current BIOS loader accepts a contiguous NexusFS file extent up to 512 KiB and a kernel memory image up to 16 MiB. The current kernel flat image is about 78 KiB and its memory image is about 2.6 MiB.

## Disk layout

- LBA 0: Stage 1 boot sector.
- LBA 1-24: Stage 2.
- LBA 25-31: reserved.
- LBA 32 onward: NexusFS v1 volume (volume-relative NexusFS LBA 0 is physical LBA 32).

There is no MBR partition table and no FAT filesystem in the BIOS raw image.

## Build and test

Build the kernel and NexusFS BIOS image from PowerShell:

    ./boot/bios/build.ps1

Run all BIOS/NexusFS QEMU checks:

    ./scripts/test-bios-nexusfs.ps1

The QEMU/SeaBIOS tests verify:

1. The real Nuvex kernel is loaded from /BOOT/KERNEL.BIN and reaches the shell.
2. Corrupted kernel file data is rejected by the inode data CRC32.
3. A corrupted kernel inode checksum is rejected.
4. A corrupted NexusFS superblock checksum is rejected.

Generated images and logs are stored under build-bios. The build script reformats only this disposable image. No physical disk has been formatted or modified.

## Current limitations

The BIOS boot path now boots the real kernel from NexusFS without FAT32. However, the kernel does not yet mount the persistent NexusFS volume after startup; its existing shell file commands still use the separate RAM NuvexFS prototype. A kernel-side block-device driver and runtime NexusFS mount are still required.

The loader currently supports one contiguous file extent, an inode table of at most 64 blocks, a kernel file up to 512 KiB and a kernel memory image up to 16 MiB. NexusFS v1 has no journaling or crash-consistency guarantees and no partition discovery. The BIOS path uses a fixed volume start at LBA 32.

The existing UEFI path remains separate and unchanged. Standard UEFI firmware still uses a FAT32 EFI System Partition to load the UEFI application. The no-FAT guarantee currently applies to the BIOS raw image and its NexusFS boot path.
