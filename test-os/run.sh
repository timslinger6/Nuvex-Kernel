#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ESP_DIR="$SCRIPT_DIR/build/esp"
OVMF_CODE="/usr/share/OVMF/OVMF_CODE_4M.fd"
OVMF_VARS_TEMPLATE="/usr/share/OVMF/OVMF_VARS_4M.fd"
OVMF_VARS="$SCRIPT_DIR/build/OVMF_VARS_4M.fd"

if ! command -v powershell.exe >/dev/null 2>&1; then
    printf '%s\n' "ERROR: powershell.exe was not found. Run this script from WSL."
    exit 1
fi

if ! command -v qemu-system-x86_64 >/dev/null 2>&1; then
    printf '%s\n' "ERROR: qemu-system-x86_64 is not installed."
    exit 1
fi

if [[ ! -f "$OVMF_CODE" || ! -f "$OVMF_VARS_TEMPLATE" ]]; then
    printf '%s\n' "ERROR: OVMF UEFI firmware files were not found in /usr/share/OVMF."
    exit 1
fi

printf '%s\n' "Building Nuvex Test OS..."
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w "$SCRIPT_DIR/build.ps1")"

mkdir -p "$SCRIPT_DIR/build"
cp "$OVMF_VARS_TEMPLATE" "$OVMF_VARS"

printf '%s\n' "Starting Nuvex Test OS in QEMU..."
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
