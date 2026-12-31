$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot

Add-Type -AssemblyName System.Drawing
$defs=Get-ChildItem out\*.def | ForEach-Object FullName
& ..\build\tcc\tcc.exe -DNDEBUG -DPREVIEW main.c vendor\qrcodegen.c vendor\picohttpparser.c @defs -lgdi32 -luser32 -o out\preview.exe
if($LASTEXITCODE){throw 'build failed'}
$env:LOCALAPPDATA=(Get-Item out\fixture).FullName
$proc=Start-Process -FilePath (Resolve-Path out\preview.exe) -WindowStyle Hidden -WorkingDirectory $PSScriptRoot -PassThru
$proc.WaitForExit(); $b=[Drawing.Bitmap]::FromFile("$PSScriptRoot\out\sample.bmp");$b.Save("$PSScriptRoot\out\preview.png",[Drawing.Imaging.ImageFormat]::Png);$b.Dispose()
