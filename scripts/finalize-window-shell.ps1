$ErrorActionPreference='Stop'
$root='E:\NuvexKernel'
$kernel=Join-Path $root 'kernel\core\kernel.c'
$k=[System.IO.File]::ReadAllText($kernel)
$k=$k.Replace('Framebuffer console initialized. Keyboard input enabled.','Framebuffer console initialized. Keyboard input enabled.' + "\n")
[System.IO.File]::WriteAllText($kernel,$k,[System.Text.UTF8Encoding]::new($false))
$shell=Join-Path $root 'kernel\shell\shell.c'
$s=[System.IO.File]::ReadAllText($shell)
$s=$s.Replace('Input: COM1 serial console.','Input: QEMU window keyboard or COM1 serial console.')
[System.IO.File]::WriteAllText($shell,$s,[System.Text.UTF8Encoding]::new($false))
