# Rebuilds res\app.ico from the BattSkyra lightning/orbit artwork.
Add-Type -AssemblyName System.Drawing
$source = Join-Path $PSScriptRoot 'BattSkyra-logo.png'
if (-not (Test-Path $source)) { throw "Missing logo source: $source" }
$sizes = 16, 20, 24, 32, 40, 48, 64, 96, 128, 256
$pngs = foreach ($s in $sizes) {
    $bmp = New-Object System.Drawing.Bitmap $s, $s, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.Clear([System.Drawing.Color]::Transparent)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $src = [System.Drawing.Image]::FromFile($source)
    # Optical centering of the supplied transparent artwork, without stretching.
    $g.DrawImage($src, [Drawing.Rectangle]::new(0,0,$s,$s), [Drawing.Rectangle]::new(54,10,1200,1200), [Drawing.GraphicsUnit]::Pixel)
    $src.Dispose(); $g.Dispose()
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    , $ms.ToArray()
}
$out = New-Object System.IO.MemoryStream
$w = New-Object System.IO.BinaryWriter $out
$w.Write([UInt16]0); $w.Write([UInt16]1); $w.Write([UInt16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $s = $sizes[$i]; $d = if ($s -ge 256) { 0 } else { $s }
    $w.Write([byte]$d); $w.Write([byte]$d); $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([UInt16]1); $w.Write([UInt16]32)
    $w.Write([UInt32]$pngs[$i].Length); $w.Write([UInt32]$offset)
    $offset += $pngs[$i].Length
}
foreach ($p in $pngs) { $w.Write($p) }
[System.IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'app.ico'), $out.ToArray())

$web = Join-Path $PSScriptRoot '../docs'
[IO.File]::WriteAllBytes((Join-Path $web 'mark.png'), $pngs[-1])
[IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'mark.png'), $pngs[-2])
$uri = [Convert]::ToBase64String($pngs[-1])
$svg = '<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 256 256"><image width="256" height="256" xlink:href="data:image/png;base64,'+$uri+'"/></svg>'
foreach($name in 'app.svg','logo.svg','../docs/mark.svg') { [IO.File]::WriteAllText((Join-Path $PSScriptRoot $name),$svg) }
$src=[Drawing.Image]::FromFile((Join-Path $web 'mark.png'))
foreach($wide in $false,$true){
    if($wide){ $name='wizard.bmp'; $width=328; $height=628; $side=292 }else{ $name='wizard-small.bmp';$width=110; $height=110; $side=108 }
    $canvas=[Drawing.Bitmap]::new($width,$height,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $g=[Drawing.Graphics]::FromImage($canvas)
    $g.Clear([Drawing.Color]::White)
    if($wide){
        $brush=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Point]::new(0,0),[Drawing.Point]::new(240,628),[Drawing.Color]::FromArgb(17,30,62),[Drawing.Color]::FromArgb(36,59,126))
        $g.FillRectangle($brush,0,0,$width,$height);$brush.Dispose()
    }
    $g.InterpolationMode='HighQualityBicubic';$g.PixelOffsetMode='HighQuality'
    $g.DrawImage($src,[int](($width-$side)/2),[int](($height-$side)/2),$side,$side)
    $g.Dispose();$canvas.Save((Join-Path $PSScriptRoot $name),[Drawing.Imaging.ImageFormat]::Bmp);$canvas.Dispose()
}
$src.Dispose()
