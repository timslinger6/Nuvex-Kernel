#!/usr/bin/env bash
set -euo pipefail

ROOT="/mnt/e/NuvexKernel"
ESP_DIR="$ROOT/build-release/esp"
OVMF_CODE="/usr/share/OVMF/OVMF_CODE_4M.fd"
OVMF_VARS_TEMPLATE="/usr/share/OVMF/OVMF_VARS_4M.fd"
OVMF_VARS="$ROOT/build-release/OVMF_VARS_KERNEL_4M.fd"

if [[ ! -f "$ESP_DIR/EFI/BOOT/BOOTX64.EFI" || ! -f "$ESP_DIR/nuvex-kernel.elf" ]]; then
    printf '%s\n' "ERROR: Release kernel build files are missing. Run scripts/build-release.ps1 first."
    exit 1
fi

cp "$OVMF_VARS_TEMPLATE" "$OVMF_VARS"
printf '%s\n' "Starting the standalone Nuvex Kernel 0.3.0 Release build..."
printf '%s\n' "No Test OS desktop is included. The kernel shell is displayed in the QEMU window. Click the QEMU window and type commands."
exec qemu-system-x86_64 \
    -machine q35 \
    -m 2048 \
    -cpu qemu64 \
    -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
    -drive if=pflash,format=raw,file="$OVMF_VARS" \
    -drive format=raw,file="fat:rw:$ESP_DIR" \
    -serial stdio \
    -display gtk \
    -net none
