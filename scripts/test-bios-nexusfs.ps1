$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$BuildScript = Join-Path $Root 'boot/bios/build.ps1'
$Output = Join-Path $Root 'build-bios'
$BaseImage = Join-Path $Output 'nuvex-bios.img'
$TestDirectory = Join-Path $Output 'tests'
New-Item -ItemType Directory -Path $TestDirectory -Force | Out-Null

& $BuildScript
if ($LASTEXITCODE -ne 0) { throw 'BIOS image build failed.' }

function Invoke-QemuCheck {
    param(
        [string]$ImagePath,
        [string]$LogPath,
        [string]$ExpectedText,
        [string]$TestName
    )

    $imageWsl = $ImagePath.Replace([char]92, '/').Replace('E:', '/mnt/e')
    $logWsl = $LogPath.Replace([char]92, '/').Replace('E:', '/mnt/e')
    $bashCommand = 'rm -f "{0}"; timeout 3s qemu-system-x86_64 -machine pc -m 128M -drive file="{1}",format=raw,if=ide -boot c -display none -serial file:"{0}" -monitor none -no-reboot -no-shutdown 2>/dev/null; rc=$?; if [ $rc -ne 124 ]; then exit $rc; fi; cat "{0}"' -f $logWsl, $imageWsl
    $output = (& wsl.exe -e bash -lc $bashCommand 2>&1 | Out-String)
    if ($LASTEXITCODE -ne 0) { throw "QEMU failed during test '$TestName': $output" }
    if ($output -notmatch [regex]::Escape($ExpectedText)) {
        throw "Test '$TestName' failed. Expected '$ExpectedText'. Output: $output"
    }
    Write-Output "PASS: $TestName"
}

$baseBytes = [System.IO.File]::ReadAllBytes($BaseImage)
$volumeOffset = 32 * 512
$inodeStart = [BitConverter]::ToUInt64($baseBytes, $volumeOffset + 40)
$inodeCount = [BitConverter]::ToUInt64($baseBytes, $volumeOffset + 64)
$inodeTableOffset = [int]((32 + $inodeStart) * 512)
$kernelInodeOffset = -1
$kernelFirstBlock = 0

for ($index = 1; $index -le $inodeCount; ++$index) {
    $offset = $inodeTableOffset + (($index - 1) * 128)
    $nodeId = [BitConverter]::ToUInt64($baseBytes, $offset)
    if ($nodeId -eq 0) { continue }
    $name = [System.Text.Encoding]::ASCII.GetString($baseBytes, $offset + 48, 64).TrimEnd([char]0)
    if ($name -eq 'KERNEL.BIN') {
        $kernelInodeOffset = $offset
        $kernelFirstBlock = [BitConverter]::ToUInt64($baseBytes, $offset + 24)
        break
    }
}
if ($kernelInodeOffset -lt 0) { throw 'Generated NexusFS image does not contain /BOOT/KERNEL.BIN.' }

Invoke-QemuCheck -ImagePath $BaseImage -LogPath (Join-Path $TestDirectory 'good.log') -ExpectedText 'NUVEX KERNEL SHELL 0.5.0' -TestName 'boot the real kernel from NexusFS into the shell'
$goodLog = [System.IO.File]::ReadAllText((Join-Path $TestDirectory 'good.log'))
foreach ($marker in @('NexusFS file data CRC32: PASS','BIOS E820 memory map normalized: PASS','Boot mode: Legacy BIOS.','C23: range validation and secure memory primitives passed.','C++23: checked arithmetic and secure memory primitives passed.','Rust no_std: range, CRC32 and secure memory primitives passed.','Zig 0.17.1: range, CRC32 and secure memory primitives passed.')) {
    if (-not $goodLog.Contains($marker)) { throw "Successful kernel boot log is missing: $marker" }
}

foreach ($marker in @('SECURITY: Stack canary initialized before C kernel entry.','VM SECURITY: Boot stack guard page is unmapped.')) {
    if (-not $goodLog.Contains($marker)) { throw "Stack protection log is missing: $marker" }
}

foreach ($marker in @('VM SECURITY: Kernel mappings split into 4 KiB pages.','VM SECURITY: Kernel text is read-only and executable.','VM SECURITY: Kernel data and BSS are non-executable (NX).','VM SECURITY: Kernel page permission self-test passed.')) {
    if (-not $goodLog.Contains($marker)) { throw "Kernel memory protection log is missing: $marker" }
}

$badDataImage = Join-Path $TestDirectory 'bad-kernel-data.img'
$badDataBytes = [System.IO.File]::ReadAllBytes($BaseImage)
$dataOffset = [int]((32 + $kernelFirstBlock) * 512)
$badDataBytes[$dataOffset] = [byte]($badDataBytes[$dataOffset] -bxor 1)
[System.IO.File]::WriteAllBytes($badDataImage, $badDataBytes)
Invoke-QemuCheck -ImagePath $badDataImage -LogPath (Join-Path $TestDirectory 'bad-data.log') -ExpectedText 'NexusFS: kernel file data checksum mismatch.' -TestName 'reject corrupted kernel data'

$badInodeImage = Join-Path $TestDirectory 'bad-kernel-inode.img'
$badInodeBytes = [System.IO.File]::ReadAllBytes($BaseImage)
$badInodeBytes[$kernelInodeOffset + 44] = [byte]($badInodeBytes[$kernelInodeOffset + 44] -bxor 1)
[System.IO.File]::WriteAllBytes($badInodeImage, $badInodeBytes)
Invoke-QemuCheck -ImagePath $badInodeImage -LogPath (Join-Path $TestDirectory 'bad-inode.log') -ExpectedText 'NexusFS: /BOOT/KERNEL.BIN not found or inode invalid.' -TestName 'reject corrupted kernel inode'

$badSuperblockImage = Join-Path $TestDirectory 'bad-superblock.img'
$badSuperblockBytes = [System.IO.File]::ReadAllBytes($BaseImage)
$badSuperblockBytes[$volumeOffset + 100] = [byte]($badSuperblockBytes[$volumeOffset + 100] -bxor 1)
[System.IO.File]::WriteAllBytes($badSuperblockImage, $badSuperblockBytes)
Invoke-QemuCheck -ImagePath $badSuperblockImage -LogPath (Join-Path $TestDirectory 'bad-superblock.log') -ExpectedText 'NexusFS superblock validation failed.' -TestName 'reject corrupted NexusFS superblock'

Write-Output 'Nuvex BIOS NexusFS tests: PASS (4/4)'
Write-Output "Test logs: $TestDirectory"
