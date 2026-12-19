$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$DebugMode = $false
$Mode = if ($DebugMode) { 'debug' } else { 'release' }
$BuildRoot = Join-Path $Root "build-$Mode"
$KernelBuild = Join-Path $BuildRoot 'kernel'
$UefiBuild = Join-Path $BuildRoot 'uefi'
$EspRoot = Join-Path $BuildRoot 'esp'
$BootDirectory = Join-Path $EspRoot 'EFI\BOOT'
New-Item -ItemType Directory -Path $KernelBuild,$UefiBuild,$BootDirectory -Force | Out-Null

$DebugOption = if ($DebugMode) { 'ON' } else { 'OFF' }
cmake -S $Root -B $KernelBuild -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_ASM_COMPILER=clang -DCMAKE_C_COMPILER_TARGET=x86_64-unknown-none-elf -DCMAKE_CXX_COMPILER_TARGET=x86_64-unknown-none-elf -DCMAKE_ASM_COMPILER_TARGET=x86_64-unknown-none-elf "-DNUVEX_DEBUG_BUILD=$DebugOption"
if ($LASTEXITCODE -ne 0) { throw "Nuvex Kernel $Mode CMake configuration failed." }
cmake --build $KernelBuild --verbose
if ($LASTEXITCODE -ne 0) { throw "Nuvex Kernel $Mode build failed." }

$UefiDefine = if ($DebugMode) { '-DNUVEX_DEBUG_BUILD=1' } else { '-DNUVEX_DEBUG_BUILD=0' }
clang --target=x86_64-pc-win32-coff -fshort-wchar -ffreestanding -fno-stack-protector -fno-builtin -mno-red-zone -Wall -Wextra -Werror $UefiDefine "-I$Root\include" "-I$Root\boot\uefi" -c "$Root\boot\uefi\bootloader.c" -o "$UefiBuild\bootloader.obj"
if ($LASTEXITCODE -ne 0) { throw "Nuvex Kernel $Mode UEFI compilation failed." }
lld-link /subsystem:efi_application /entry:efi_main /nodefaultlib /machine:x64 /filealign:512 /dynamicbase /nxcompat "/out:$UefiBuild\BOOTX64.EFI" "$UefiBuild\bootloader.obj"
if ($LASTEXITCODE -ne 0) { throw "Nuvex Kernel $Mode UEFI link failed." }

Copy-Item "$UefiBuild\BOOTX64.EFI" "$BootDirectory\BOOTX64.EFI" -Force
Copy-Item "$KernelBuild\nuvex-kernel.elf" "$EspRoot\nuvex-kernel.elf" -Force
Write-Output ""
Write-Output "NUVEX KERNEL 0.5.0 $($Mode.ToUpperInvariant()) BUILD: SUCCESS"
Write-Output "UEFI application: $BootDirectory\BOOTX64.EFI"
Write-Output "Kernel image:     $EspRoot\nuvex-kernel.elf"
Write-Output 'Boot using UEFI firmware and a FAT32 EFI System Partition.'


