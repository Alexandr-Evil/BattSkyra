param([string]$Compiler = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe")
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$version = (Get-Content "$root/VERSION" -Raw).Trim()
if ((Get-Item "$root/BattSkyra.exe").VersionInfo.ProductVersion -ne $version) { throw 'Check version and rebuild BattSkyra.exe' }
& (Join-Path $PSScriptRoot 'prepare-headsetcontrol.ps1')
# Inno Setup 6 may interpret BOM-less UTF-8 as the local ANSI code page.
$scriptBytes = [IO.File]::ReadAllBytes("$PSScriptRoot/BattSkyra.iss")
if ([BitConverter]::ToString($scriptBytes, 0, 3) -ne 'EF-BB-BF') { throw 'Save BattSkyra.iss as UTF-8 with BOM before compiling.' }
& $Compiler /Qp "/DAppVersion=$version" "$PSScriptRoot/BattSkyra.iss"
if ($LASTEXITCODE) { throw 'Installer compilation failed' }
