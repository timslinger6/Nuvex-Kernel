$ErrorActionPreference = 'Stop'
$root = 'E:\NuvexKernel'
$source = Join-Path $root 'kernel\shell\shell.c'
$backupDir = Join-Path $root 'backups\sudo-passwordless-20261215'
New-Item -ItemType Directory -Path $backupDir -Force | Out-Null
if (-not (Test-Path (Join-Path $backupDir 'shell.c'))) { Copy-Item $source (Join-Path $backupDir 'shell.c') }
$content = [System.IO.File]::ReadAllText($source)
if (-not $content.Contains('temporary administrator authorization granted for this command.')) { throw 'Expected sudo message was not found.' }
$content = $content.Replace('temporary administrator authorization granted for this command.', 'passwordless administrator execution enabled for this command.')
$content = $content.Replace('NOTICE: no password database exists yet; this is not a secure multi-user boundary.', 'Passwordless mode: this development shell does not request a password.')
$oldBuild = '        case 42U: nuvex_serial_write("Build mode: RELEASE for this Test OS image.\n"); return 0;'
$newBuild = @'
        case 42U:
#if NUVEX_DEBUG_BUILD
            nuvex_serial_write("Build mode: DEBUG.\n");
#else
            nuvex_serial_write("Build mode: RELEASE.\n");
#endif
            return 0;
'@
if (-not $content.Contains($oldBuild)) { throw 'Expected build-mode command was not found.' }
$content = $content.Replace($oldBuild, $newBuild.TrimEnd())
[System.IO.File]::WriteAllText($source, $content, [System.Text.UTF8Encoding]::new($false))
Write-Output 'Passwordless sudo output updated; build-mode reporting fixed.'
