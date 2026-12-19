$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Source = Join-Path $Root 'boot/bios'
$Output = Join-Path $Root 'build-bios'
$KernelBuild = Join-Path $Output 'kernel'
$KernelElf = Join-Path $KernelBuild 'nuvex-kernel.elf'
$FlatKernel = Join-Path $Output 'nuvex-kernel-flat.bin'
$Image = Join-Path $Output 'nuvex-bios.img'
$Stage1 = Join-Path $Output 'stage1.bin'
$Stage2 = Join-Path $Output 'stage2.bin'
$ImageTool = Join-Path $Output 'nexusfs-image.exe'

New-Item -ItemType Directory -Path $Output -Force | Out-Null

cmake -S $Root -B $KernelBuild -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_ASM_COMPILER=clang -DCMAKE_C_COMPILER_TARGET=x86_64-unknown-none-elf -DCMAKE_CXX_COMPILER_TARGET=x86_64-unknown-none-elf -DCMAKE_ASM_COMPILER_TARGET=x86_64-unknown-none-elf -DNUVEX_DEBUG_BUILD=OFF
if ($LASTEXITCODE -ne 0) { throw 'BIOS kernel CMake configuration failed.' }

cmake --build $KernelBuild --verbose
if ($LASTEXITCODE -ne 0) { throw 'BIOS kernel build failed.' }

$ElfWsl = $KernelElf.Replace([char]92, '/').Replace('E:', '/mnt/e')
$FlatWsl = $FlatKernel.Replace([char]92, '/').Replace('E:', '/mnt/e')
& wsl.exe -e bash -lc "llvm-objcopy -O binary '$ElfWsl' '$FlatWsl'"
if ($LASTEXITCODE -ne 0) { throw 'Could not create the flat BIOS kernel image.' }

$symbols = & wsl.exe -e bash -lc "llvm-nm -n '$ElfWsl'"
if ($LASTEXITCODE -ne 0) { throw 'Could not inspect BIOS kernel linker symbols.' }
$endLine = $symbols | Where-Object { $_ -match '\s__kernel_end$' } | Select-Object -First 1
if ($endLine -notmatch '^([0-9A-Fa-f]+)\s+\w\s+__kernel_end$') {
    throw 'The BIOS kernel linker did not export __kernel_end.'
}
$kernelEnd = [Convert]::ToUInt64($Matches[1], 16)
if ($kernelEnd -le 0x100000) { throw 'Invalid BIOS kernel memory end address.' }
$kernelMemorySize = $kernelEnd - 0x100000

$nasm = Get-Command nasm -ErrorAction Stop
$clang = Get-Command clang -ErrorAction Stop

& $nasm.Source -f bin (Join-Path $Source 'stage1.asm') -o $Stage1
if ($LASTEXITCODE -ne 0) { throw 'BIOS stage 1 assembly failed.' }

& $nasm.Source -f bin (Join-Path $Source 'stage2.asm') -o $Stage2
if ($LASTEXITCODE -ne 0) { throw 'BIOS stage 2 assembly failed.' }

$stage1Bytes = [System.IO.File]::ReadAllBytes($Stage1)
$stage2Bytes = [System.IO.File]::ReadAllBytes($Stage2)
if ($stage1Bytes.Length -ne 512) { throw 'Stage 1 must be exactly 512 bytes.' }
if ($stage2Bytes.Length -ne 12288) { throw 'Stage 2 must be exactly 12288 bytes (24 sectors).' }

& $clang.Source -std=c17 -Wall -Wextra -Werror -I (Join-Path $Root 'include') (Join-Path $Root 'tools/nexusfs_image.c') (Join-Path $Root 'kernel/fs/nexusfs_disk.c') -o $ImageTool
if ($LASTEXITCODE -ne 0) { throw 'NexusFS image tool compilation failed.' }

& $ImageTool $Image $FlatKernel $kernelMemorySize
if ($LASTEXITCODE -ne 0) { throw 'NexusFS BIOS image creation failed.' }

$stream = [System.IO.File]::Open($Image, [System.IO.FileMode]::Open, [System.IO.FileAccess]::ReadWrite, [System.IO.FileShare]::None)
try {
    $stream.Position = 0
    $stream.Write($stage1Bytes, 0, $stage1Bytes.Length)
    $stream.Position = 512
    $stream.Write($stage2Bytes, 0, $stage2Bytes.Length)
    $stream.Flush()
}
finally {
    $stream.Dispose()
}

Write-Output 'NUVEX BIOS BOOTLOADER BUILD: SUCCESS'
Write-Output "Kernel ELF: $KernelElf"
Write-Output "Kernel flat image: $FlatKernel"
Write-Output "Kernel memory size: $kernelMemorySize bytes"
Write-Output "Disk image: $Image"
Write-Output 'Layout: LBA 0 = boot sector; LBA 1-24 = Stage 2; LBA 25-31 = reserved; LBA 32+ = NexusFS; no partition table or FAT filesystem.'
