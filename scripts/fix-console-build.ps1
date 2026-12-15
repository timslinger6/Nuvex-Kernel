$p='E:\NuvexKernel\kernel\console\console.c'
$c=[System.IO.File]::ReadAllText($p)
$c=$c.Replace(" case '|': { for(uint32_t i=0;i<7;i++) rows[i]=4; break; }","")
[System.IO.File]::WriteAllText($p,$c,[System.Text.UTF8Encoding]::new($false))
