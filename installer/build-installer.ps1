param([string]$Compiler = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe")
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$version = (Get-Content "$root/VERSION" -Raw).Trim()
if ((Get-Item "$root/BattSkyra.exe").VersionInfo.ProductVersion -ne $version) { throw 'Check version and rebuild BattSkyra.exe' }
& (Join-Path $PSScriptRoot 'prepare-headsetcontrol.ps1')
& $Compiler /Qp "/DAppVersion=$version" "$PSScriptRoot/BattSkyra.iss"
if ($LASTEXITCODE) { throw 'Installer compilation failed' }
