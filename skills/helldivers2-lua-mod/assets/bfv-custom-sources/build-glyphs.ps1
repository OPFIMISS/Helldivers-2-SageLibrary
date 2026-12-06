param([Parameter(Mandatory=$true)][string]$HellForgeRoot)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $HellForgeRoot).Path
$mod = Join-Path $root 'mods/BFV Hit and Kill Feedback v2.3.1'
Add-Type -AssemblyName System.Drawing
$source = [IO.File]::ReadAllText((Join-Path $mod 'BFV-HellForge.lua'))
$source += [IO.File]::ReadAllText((Join-Path $mod 'src/custom_sources.json'))
$characters = @($source.ToCharArray() | Where-Object { [int]$_ -gt 127 } | Sort-Object -Unique)
$bitmap = [Drawing.Bitmap]::new(16,16)
$graphics = [Drawing.Graphics]::FromImage($bitmap)
$graphics.TextRenderingHint = [Drawing.Text.TextRenderingHint]::SingleBitPerPixelGridFit
$font = [Drawing.Font]::new('SimSun',16,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
$format = [Drawing.StringFormat]::GenericTypographic.Clone()
$lines = [Collections.Generic.List[string]]::new()
$lines.Add('-- Generated local 16x16 glyph masks; no runtime font resource.')
$lines.Add('return {')
try {
    foreach ($character in $characters) {
        $graphics.Clear([Drawing.Color]::Black)
        $graphics.DrawString([string]$character,$font,[Drawing.Brushes]::White,0,0,$format)
        $hex = ''
        for ($y=0; $y -lt 16; $y++) {
            $mask=0
            for ($x=0; $x -lt 16; $x++) {
                if ($bitmap.GetPixel($x,$y).R -ge 96) { $mask=$mask -bor (1 -shl (15-$x)) }
            }
            $hex += $mask.ToString('x4')
        }
        if ($hex -notmatch '[1-9a-f]') { continue }
        $lines.Add(" ['$character']='$hex',")
    }
    $lines.Add('}')
    [IO.File]::WriteAllText((Join-Path $mod 'hellforge_glyphs.lua'),($lines -join "`n")+"`n",[Text.UTF8Encoding]::new($false))
} finally {
    $format.Dispose();$font.Dispose();$graphics.Dispose();$bitmap.Dispose()
}
Write-Output "Generated $($lines.Count-3) local BFV glyphs."
