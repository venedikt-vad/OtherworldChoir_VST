param(
    [Parameter(Mandatory = $true)][string]$OutputDir
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
[void][IO.Directory]::CreateDirectory($OutputDir)

# Match the palette in Plugin/Editor.cpp and reuse the actual spire geometry.
$ice = [Drawing.ColorTranslator]::FromHtml('#F2F7FF')
$diamond = [Drawing.ColorTranslator]::FromHtml('#8899AD')
$slate = [Drawing.ColorTranslator]::FromHtml('#434E59')
$logo = New-Object Xml.XmlDocument
$logo.Load((Join-Path $PSScriptRoot '..\Docs\SVG\Logo.svg'))
$spires = $logo.SelectNodes('//*[@id="ICON"]/*[local-name()="polygon"]')

function Draw-Spires($graphics, [float]$x, [float]$y, [float]$size, $color) {
    $brush = [Drawing.SolidBrush]::new($color)
    try {
        foreach ($spire in $spires) {
            $coords = $spire.GetAttribute('points').Split(' ')
            $points = for ($i = 0; $i -lt $coords.Length; $i += 2) {
                [Drawing.PointF]::new($x + ([double]$coords[$i] - 165.43) * $size / 51.4,
                    $y + ([double]$coords[$i + 1] - 16.2) * $size / 51.4)
            }
            $graphics.FillPolygon($brush, [Drawing.PointF[]]$points)
        }
    } finally { $brush.Dispose() }
}

function Draw-Badge([int]$size) {
    $bitmap = [Drawing.Bitmap]::new($size, $size)
    $graphics = [Drawing.Graphics]::FromImage($bitmap)
    $graphics.SmoothingMode = 'AntiAlias'
    $brush = [Drawing.Drawing2D.LinearGradientBrush]::new(
        [Drawing.Rectangle]::new(0, 0, $size, $size), $diamond, $slate, 90.0)
    try {
        $mid = $size * 0.5
        $near = $size * 0.045
        $far = $size - $near
        $graphics.FillPolygon($brush, [Drawing.PointF[]]@(
            [Drawing.PointF]::new($mid, $near), [Drawing.PointF]::new($far, $mid),
            [Drawing.PointF]::new($mid, $far), [Drawing.PointF]::new($near, $mid)))
        Draw-Spires $graphics $mid ($size * 0.29) ($size * 0.35) $ice
        return $bitmap
    } finally { $brush.Dispose(); $graphics.Dispose() }
}

$width = 492
$height = 942
$panel = [Drawing.Bitmap]::new($width, $height)
$g = [Drawing.Graphics]::FromImage($panel)
# Fill adjacent gradient triangles without antialiasing their shared edge.
$g.SmoothingMode = 'None'
$g.TextRenderingHint = 'AntiAliasGridFit'
$g.Clear($ice)
$center = $width / 2
foreach ($edge in @(0, $height)) {
    $direction = if ($edge -eq 0) { 1 } else { -1 }
    $w = $width * 0.48
    $h = $height * 0.5
    foreach ($side in @(-1, 1)) {
        # Same gradients normal to the sloping edges as the plugin backdrop.
        $dx = $w * $h * $h / ($w * $w + $h * $h)
        $dy = $h * $w * $w / ($w * $w + $h * $h)
        $brush = [Drawing.Drawing2D.LinearGradientBrush]::new(
            [Drawing.PointF]::new($center, $edge),
            [Drawing.PointF]::new($center + $side * $dx, $edge + $direction * $dy), $diamond, $ice)
        $brush.WrapMode = 'TileFlipXY'
        $g.FillPolygon($brush, [Drawing.PointF[]]@(
            [Drawing.PointF]::new($center, $edge),
            [Drawing.PointF]::new($center + $side * $w, $edge),
            [Drawing.PointF]::new($center, $edge + $direction * $h)))
        $brush.Dispose()
    }
}
$badge = Draw-Badge 180
$g.DrawImageUnscaled($badge, ($center - 90), 344)
$badge.Dispose()
$font = [Drawing.Font]::new('Corbel', 39, [Drawing.FontStyle]::Regular, [Drawing.GraphicsUnit]::Pixel)
$brush = [Drawing.SolidBrush]::new($slate)
$format = [Drawing.StringFormat]::new()
$format.Alignment = 'Center'
$g.DrawString('OTHERWORLD CHOIR', $font, $brush, [Drawing.PointF]::new($center, 532), $format)
$panel.Save((Join-Path $OutputDir 'Wizard.png'), [Drawing.Imaging.ImageFormat]::Png)
$format.Dispose(); $brush.Dispose(); $font.Dispose(); $g.Dispose(); $panel.Dispose()

$badge = Draw-Badge 192
$badge.Save((Join-Path $OutputDir 'WizardBadge.png'), [Drawing.Imaging.ImageFormat]::Png)
$badge.Dispose()

# ICO directory followed by one PNG per size, for Explorer and the wizard.
$sizes = @(16, 24, 32, 48, 64, 128, 256)
$images = foreach ($size in $sizes) {
    $bitmap = Draw-Badge $size
    $data = [IO.MemoryStream]::new()
    $bitmap.Save($data, [Drawing.Imaging.ImageFormat]::Png)
    ,($data.ToArray())
    $data.Dispose(); $bitmap.Dispose()
}
$icon = [IO.BinaryWriter]::new([IO.File]::Create((Join-Path $OutputDir 'Setup.ico')))
try {
    $icon.Write([uint16]0)
    $icon.Write([uint16]1)
    $icon.Write([uint16]$sizes.Count)
    $offset = 6 + 16 * $sizes.Count
    for ($i = 0; $i -lt $sizes.Count; $i++) {
        $side = [byte]($sizes[$i] % 256)
        $icon.Write($side); $icon.Write($side)
        $icon.Write([uint16]0)
        $icon.Write([uint16]1)
        $icon.Write([uint16]32)
        $icon.Write([uint32]$images[$i].Length)
        $icon.Write([uint32]$offset)
        $offset += $images[$i].Length
    }
    foreach ($image in $images) { $icon.Write([byte[]]$image) }
} finally { $icon.Dispose() }
