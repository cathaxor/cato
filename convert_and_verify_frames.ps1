Add-Type -AssemblyName System.Drawing

$dir = "E:\tepu\cato-cpp\verification_screenshots"
$bmps = Get-ChildItem "$dir\*.bmp"

foreach ($b in $bmps) {
    $img = [System.Drawing.Bitmap]::FromFile($b.FullName)
    $pngPath = "$dir\$($b.BaseName).png"
    
    # Save a 4x scaled version on dark navy background for clean viewing
    $scaled = New-Object System.Drawing.Bitmap(($img.Width * 4), ($img.Height * 4))
    $g = [System.Drawing.Graphics]::FromImage($scaled)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Half
    $g.Clear([System.Drawing.Color]::FromArgb(255, 15, 23, 42)) # Deep navy desktop
    
    for ($y = 0; $y -lt $img.Height; $y++) {
        for ($x = 0; $x -lt $img.Width; $x++) {
            $p = $img.GetPixel($x, $y)
            if ($p.A -gt 0) {
                $br = New-Object System.Drawing.SolidBrush($p)
                $g.FillRectangle($br, ($x * 4), ($y * 4), 4, 4)
                $br.Dispose()
            }
        }
    }
    
    $scaled.Save($pngPath, [System.Drawing.Imaging.ImageFormat]::Png)
    $scaled.Dispose()
    $g.Dispose()
    $img.Dispose()
    Write-Host "Exported $($b.BaseName).png"
}

# Create a composite sheet showing all 11 poses
$sheetW = 48 * 4 * 4
$sheetH = 36 * 4 * 3
$sheet = New-Object System.Drawing.Bitmap($sheetW, $sheetH)
$sg = [System.Drawing.Graphics]::FromImage($sheet)
$sg.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
$sg.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Half
$sg.Clear([System.Drawing.Color]::FromArgb(255, 15, 23, 42))

$font = New-Object System.Drawing.Font("Segoe UI", 9, [System.Drawing.FontStyle]::Bold)
$textBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(200, 226, 232, 240))

for ($i = 0; $i -lt $bmps.Count; $i++) {
    $b = $bmps[$i]
    $img = [System.Drawing.Bitmap]::FromFile("$dir\$($b.BaseName).png")
    $gridX = ($i % 4) * (48 * 4)
    $gridY = [Math]::Floor($i / 4) * (36 * 4)
    
    $sg.DrawImage($img, $gridX, $gridY, (48 * 4), (36 * 4))
    $label = $b.BaseName.Substring(3)
    $sg.DrawString($label, $font, $textBrush, ($gridX + 8), ($gridY + (36 * 4) - 18))
    $img.Dispose()
}

$font.Dispose()
$textBrush.Dispose()
$sheet.Save("$dir\cato_running_composite_verification.png", [System.Drawing.Imaging.ImageFormat]::Png)
$sheet.Dispose()
$sg.Dispose()
Write-Host "Created cato_running_composite_verification.png"
