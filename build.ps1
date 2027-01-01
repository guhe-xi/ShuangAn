param([switch]$QA)
$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
$tcc=Join-Path $PSScriptRoot '..\build\tcc\tcc.exe'
if(!(Test-Path $tcc)){$tcc=(Get-Command tcc.exe).Source}
New-Item -Force -Type Directory -Path out | Out-Null
$libs=@{
ws2_32='WSAStartup WSACleanup socket closesocket shutdown bind listen getsockname accept send recv setsockopt ioctlsocket inet_addr ntohs'
bcrypt='BCryptGenRandom'
iphlpapi='GetIpAddrTable'
netapi32='NetShareEnum NetApiBufferFree'
shell32='SHBrowseForFolderW SHGetPathFromIDListW'
ole32='CoTaskMemFree CoInitialize CoUninitialize'
}
$defs=foreach($lib in $libs.Keys){
 "LIBRARY $lib.dll","EXPORTS",($libs[$lib] -split ' ') | Set-Content "out\$lib.def" -Encoding ASCII
 "out\$lib.def"
}
$assets=@{PAGE=[IO.File]::ReadAllBytes("$PSScriptRoot\phone.html")}
$license=foreach($file in 'vendor\qrcodegen.h','vendor\picohttpparser.h'){((Get-Content $file -Raw) -split '\*/')[0]+'*/'}
$assets.NOTICE=[Text.Encoding]::UTF8.GetBytes(($license -join [Environment]::NewLine))
$rows=foreach($key in $assets.Keys){
 "static const unsigned char $key[] = {"
 $data=$assets[$key]
 for($i=0;$i -lt $data.Length;$i+=64){($data[$i..([Math]::Min($i+63,$data.Length-1))] -join ',')+','}
 "0};"
}
$rows | Set-Content assets.h -Encoding ASCII
$name='out\ShuangAn-v1.1.2-x64.exe'
$src='main.c'
if($QA){$src='qa.c';$name='out\qa.exe'}
& $tcc -DNDEBUG $src vendor\qrcodegen.c vendor\picohttpparser.c @defs -lgdi32 -luser32 -o $name
if($LASTEXITCODE){throw 'Build failed'}
Get-Item $name | Select-Object Name,Length

