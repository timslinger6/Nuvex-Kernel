$ErrorActionPreference='Stop'
$paths=@('E:\NuvexKernel\run-kernel.sh','E:\NuvexKernel\run-kernel-debug.sh')
foreach($path in $paths){
 if(Test-Path $path){
  $c=[System.IO.File]::ReadAllText($path)
  $c=$c.Replace('The kernel shell uses COM1 serial.','The kernel shell is displayed in the QEMU window. Click the QEMU window and type commands.')
  $c=$c.Replace('Select [1] in the UEFI debug menu to boot into the kernel shell.','Select [1] in the UEFI debug menu. The shell accepts keyboard input in the QEMU window.')
  [System.IO.File]::WriteAllText($path,$c,[System.Text.UTF8Encoding]::new($false))
 }
}
Write-Output 'QEMU run instructions updated.'
