$ErrorActionPreference='Stop'
$root='E:\NuvexKernel'
$cmake=Join-Path $root 'CMakeLists.txt'
$c=[System.IO.File]::ReadAllText($cmake)
if(-not $c.Contains('kernel/console/console.c')){$c=$c.Replace('    kernel/shell/shell.c','    kernel/shell/shell.c' + [Environment]::NewLine + '    kernel/console/console.c')}
[System.IO.File]::WriteAllText($cmake,$c,[System.Text.UTF8Encoding]::new($false))
$kernel=Join-Path $root 'kernel\core\kernel.c'
$k=[System.IO.File]::ReadAllText($kernel)
if(-not $k.Contains('#include <nuvex/console.h>')){$k=$k.Replace('#include <nuvex/boot_info.h>','#include <nuvex/boot_info.h>' + [Environment]::NewLine + '#include <nuvex/console.h>')}
$needle='    nuvex_pci_initialize();'
$insert='    if (nuvex_console_initialize(boot_info)) nuvex_serial_write("Framebuffer console initialized. Keyboard input enabled.");' + [Environment]::NewLine + '    else nuvex_serial_write("Framebuffer console unavailable; using serial input.");' + [Environment]::NewLine + $needle
if(-not $k.Contains('nuvex_console_initialize(boot_info)')){$k=$k.Replace($needle,$insert)}
$needle2='    nuvex_shell_initialize();'
$insert2='    nuvex_console_clear();' + [Environment]::NewLine + $needle2
if(-not $k.Contains('nuvex_console_clear();')){$k=$k.Replace($needle2,$insert2)}
[System.IO.File]::WriteAllText($kernel,$k,[System.Text.UTF8Encoding]::new($false))
$shell=Join-Path $root 'kernel\shell\shell.c'
$s=[System.IO.File]::ReadAllText($shell)
if(-not $s.Contains('#include <nuvex/console.h>')){$s=$s.Replace('#include <nuvex/shell.h>','#include <nuvex/shell.h>' + [Environment]::NewLine + '#include <nuvex/console.h>')}
$s=$s.Replace('case 2U: nuvex_serial_write("\x1b[2J\x1b[H"); return 0;','case 2U: nuvex_console_clear(); nuvex_serial_write("\x1b[2J\x1b[H"); return 0;')
[System.IO.File]::WriteAllText($shell,$s,[System.Text.UTF8Encoding]::new($false))
Write-Output 'Framebuffer shell and keyboard input wired into the standalone kernel.'
