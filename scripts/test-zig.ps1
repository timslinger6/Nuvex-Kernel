$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$ZigDirectory = Join-Path $env:USERPROFILE 'Downloads\zig-x86_64-windows-0.17.1\zig-x86_64-windows-0.17.1'
$Zig = Join-Path $ZigDirectory 'zig.exe'

if (-not (Test-Path -LiteralPath $Zig -PathType Leaf)) {
    $Command = Get-Command zig -ErrorAction SilentlyContinue
    if ($null -eq $Command) {
        throw 'Zig compiler was not found. Add Zig 0.17.1 to PATH or place it in the Downloads directory.'
    }
    $Zig = $Command.Source
}

$Version = (& $Zig version).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Could not query the Zig compiler version.' }
if ($Version -ne '0.17.1') { throw "Expected Zig 0.17.1, found $Version." }

& $Zig test (Join-Path $Root 'kernel/languages/zig_security.zig')
if ($LASTEXITCODE -ne 0) { throw 'Zig security component tests failed.' }

Write-Output 'Nuvex Zig security tests: PASS'
