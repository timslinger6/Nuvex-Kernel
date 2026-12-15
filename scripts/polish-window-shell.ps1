$ErrorActionPreference='Stop'
$path='E:\NuvexKernel\kernel\shell\shell.c'
$c=[System.IO.File]::ReadAllText($path)
$c=$c.Replace('case 2U: nuvex_console_clear(); nuvex_serial_write("\x1b[2J\x1b[H"); return 0;','case 2U: nuvex_console_clear(); return 0;')
$c=$c.Replace('Keyboard driver queues raw PS/2 scan codes; text translation is pending.','PS/2 keyboard input translated to ASCII for the framebuffer shell.')
$c=$c.Replace('Clear the serial terminal','Clear the QEMU framebuffer console')
[System.IO.File]::WriteAllText($path,$c,[System.Text.UTF8Encoding]::new($false))
