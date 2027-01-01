# Fetch only pinned upstream release assets, never run an installer.
param([switch]$Offline)
$ErrorActionPreference='Stop'
$version='4.4.0'
$dest=Join-Path (Split-Path $PSScriptRoot -Parent) 'third_party/headsetcontrol'
New-Item -Type Directory -Force -Path $dest | Out-Null
$base="https://github.com/Sapd/HeadsetControl/releases/download/$version"
$source="headsetcontrol-$version.tar.gz"
foreach($asset in @(
    @{remote='headsetcontrol-windows-x86_64.exe';file='headsetcontrol.exe';sha='7655c4f43206a7e53891e86134d5f5b54009c00ec98fd6d6d7095ed218399c96'},
    @{remote=$source;file=$source;sha='5d807fd971bd2562b6f0c70ba5701c3d34d764cb20bbd94619402d2fc336e2e4'}
)){
    $target=Join-Path $dest $asset.file
    if(!(Test-Path -LiteralPath $target)){
        if($Offline){throw "Missing $target"}
        $tmp=Join-Path $dest ([IO.Path]::GetRandomFileName())
        try{
            Invoke-WebRequest -UseBasicParsing -Uri "$base/$($asset.remote)" -OutFile $tmp -TimeoutSec 90
            if((Get-FileHash $tmp -Algorithm SHA256).Hash -ne $asset.sha){throw 'HeadsetControl download hash mismatch'}
            Move-Item -LiteralPath $tmp -Destination $target
        }finally{if(Test-Path $tmp){Remove-Item -LiteralPath $tmp}}
    }
    if((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $asset.sha){throw "HeadsetControl hash mismatch: $target"}
    Write-Host "Verified $($asset.file)"
}
Push-Location -LiteralPath $dest
try { $license= & tar.exe -xOf $source "headsetcontrol-$version/license" } finally { Pop-Location }
if($LASTEXITCODE -ne 0 -or $license.Count -lt 600){throw 'Missing GPL text'}
$license | Set-Content (Join-Path $dest 'LICENSE.txt') -Encoding UTF8
