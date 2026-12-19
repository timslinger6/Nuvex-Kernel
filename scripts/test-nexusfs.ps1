$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Output = Join-Path $Root 'build-release'
$Test = Join-Path $Output 'nexusfs_disk_host_test.exe'
New-Item -ItemType Directory -Path $Output -Force | Out-Null
$clang = Get-Command clang -ErrorAction Stop
& $clang.Source -std=c17 -Wall -Wextra -Werror -I (Join-Path $Root 'include') (Join-Path $Root 'tests\nexusfs_disk_host_test.c') (Join-Path $Root 'kernel\fs\nexusfs_disk.c') -o $Test
if ($LASTEXITCODE -ne 0) { throw 'NexusFS host test compilation failed.' }
& $Test
if ($LASTEXITCODE -ne 0) { throw 'NexusFS host tests failed.' }
