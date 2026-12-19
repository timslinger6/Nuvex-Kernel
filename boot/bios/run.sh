#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd -- "$SCRIPT_DIR/../.." && pwd)"
IMAGE="$ROOT_DIR/build-bios/nuvex-bios.img"

if ! command -v qemu-system-x86_64 >/dev/null 2>&1; then
    printf '%s\n' 'ERROR: qemu-system-x86_64 is not installed.'
    exit 1
fi

if [[ ! -f "$IMAGE" ]]; then
    printf '%s\n' 'ERROR: BIOS image not found. Build it first with boot/bios/build.ps1.'
    exit 1
fi

exec qemu-system-x86_64 \
    -machine pc \
    -m 128M \
    -drive "file=$IMAGE,format=raw,if=ide" \
    -boot c \
    -serial stdio \
    -display gtk \
    -no-reboot \
    -no-shutdown
