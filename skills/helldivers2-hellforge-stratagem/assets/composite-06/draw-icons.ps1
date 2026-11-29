param([string[]]$Names = @())
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$art = Join-Path $PSScriptRoot 'art'
[void][IO.Directory]::CreateDirectory($art)

function Paint-Icon($name, $draw) {
    if ($Names.Count -gt 0 -and $name -notin $Names) { return }
    $bitmap = [Drawing.Bitmap]::new(256, 256)
    $g = [Drawing.Graphics]::FromImage($bitmap)
    $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.Clear([Drawing.Color]::Black)
    $base = [Drawing.Brushes]::Red
    $mark = [Drawing.Brushes]::Lime
    & $draw
    $bitmap.Save((Join-Path $art "$name.png"), [Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose()
    $bitmap.Dispose()
}

function Poly($brush, [int[]]$xy) {
    $points = for ($i = 0; $i -lt $xy.Length; $i += 2) { [Drawing.Point]::new($xy[$i], $xy[$i + 1]) }
    $g.FillPolygon($brush, [Drawing.Point[]]$points)
}

Paint-Icon 'optical' {
    Poly $base @(81,49, 175,49, 191,66, 191,186, 173,207, 83,207, 65,186, 65,66)
    $g.FillRectangle($base, 91, 33, 74, 12)
    $g.FillRectangle($base, 46, 77, 13, 105)
    $g.FillRectangle($base, 197, 77, 13, 105)
    Poly $mark @(76,128, 104,104, 152,104, 180,128, 152,152, 104,152)
    Poly ([Drawing.Brushes]::Black) @(90,128, 110,115, 146,115, 166,128, 146,141, 110,141)
    $g.FillEllipse($mark, 117, 117, 22, 22)
    Poly $mark @(145,86, 157,86, 112,170, 100,170)
}

Paint-Icon 'seaf' {
    Poly $base @(35,142, 52,128, 93,128, 105,141, 105,194, 35,194)
    Poly $base @(151,141, 163,128, 204,128, 221,142, 221,194, 151,194)
    $g.FillEllipse($base, 51, 83, 42, 42)
    $g.FillEllipse($base, 163, 83, 42, 42)
    Poly $mark @(85,151, 106,133, 150,133, 171,151, 171,207, 85,207)
    Poly $mark @(102,99, 112,86, 144,86, 154,99, 154,119, 145,130, 111,130, 102,119)
    $g.FillRectangle([Drawing.Brushes]::Black, 109, 103, 38, 8)
    Poly $mark @(84,72, 128,40, 172,72, 172,84, 128,56, 84,84)
    Poly ([Drawing.Brushes]::Black) @(107,161, 128,173, 149,161, 149,172, 128,184, 107,172)
}

Paint-Icon 'light_supply' {
    $g.FillRectangle($base, 39, 63, 178, 23)
    $g.FillRectangle($base, 72, 43, 18, 58)
    $g.FillRectangle($base, 166, 43, 18, 58)
    Poly $base @(57,96, 199,96, 210,111, 210,194, 195,210, 61,210, 46,194, 46,111)
    Poly $mark @(57,101, 199,101, 199,132, 176,145, 80,145, 57,132)
    $g.FillRectangle([Drawing.Brushes]::Black, 116, 104, 24, 35)
    $g.FillRectangle($mark, 120, 114, 16, 42)
    foreach ($x in @(79,158)) {
        Poly $mark @($x,166, ($x+9),155, ($x+18),166, ($x+18),192, $x,192)
    }
}

Paint-Icon 'thunder' {
    Poly $base @(29,117, 51,97, 165,97, 178,108, 211,108, 211,130, 174,130, 160,143, 92,143, 80,162, 49,162, 54,137, 29,137)
    $g.FillRectangle($base, 113, 143, 18, 30)
    $g.FillRectangle($base, 81, 85, 55, 8)
    Poly $mark @(161,37, 126,76, 151,76, 121,116, 179,65, 152,65, 174,37)
    Poly $base @(35,171, 74,171, 82,181, 82,215, 28,215, 28,181)
    $g.FillRectangle($mark, 39, 185, 8, 20)
    $g.FillRectangle($mark, 58, 185, 8, 20)
    Poly $mark @(87,181, 105,181, 105,168, 114,168, 114,191, 87,191)
}

Paint-Icon 'storm' {
    Poly $base @(27,119, 47,99, 164,99, 179,110, 216,110, 216,133, 176,133, 160,147, 94,147, 79,167, 46,167, 53,139, 27,139)
    $g.FillRectangle($base,110,147,19,29)
    Poly $mark @(130,26, 99,66, 124,66, 101,101, 152,55, 130,55, 150,26)
    Poly $mark @(181,44, 158,73, 175,73, 160,96, 198,63, 181,63, 196,44)
    Poly $base @(31,179, 41,169, 73,169, 84,179, 84,218, 31,218)
    $g.FillRectangle($mark,42,181,10,25)
    $g.FillRectangle($mark,63,181,10,25)
    Poly $mark @(88,184, 106,184, 106,170, 116,170, 116,195, 88,195)
    Poly $mark @(145,162, 159,176, 146,189, 160,202, 153,212, 130,189, 143,176, 135,168)
    $g.FillEllipse($mark,181,168,17,17)
    $g.FillEllipse($mark,204,194,17,17)
    Poly $mark @(174,180, 186,188, 177,197, 190,204, 185,213, 161,199, 170,189, 166,186)
}

Paint-Icon 'ripper' {
    Poly $base @(27,115, 50,96, 168,96, 182,108, 221,108, 221,133, 177,133, 162,147, 94,147, 80,168, 47,168, 54,137, 27,137)
    $g.FillRectangle($base,113,147,18,27)
    $g.FillRectangle($base,95,79,54,10)
    Poly $base @(29,179, 39,169, 73,169, 83,179, 83,218, 29,218)
    $g.FillRectangle($mark,40,181,10,25)
    $g.FillRectangle($mark,62,181,10,25)
    Poly $mark @(87,183, 104,183, 104,169, 114,169, 114,194, 87,194)
    foreach ($p in @(@(151,33),@(174,45),@(194,62),@(125,51),@(147,65),@(169,78))) {
        $g.FillEllipse($mark,$p[0],$p[1],11,11)
    }
    Poly $mark @(141,203, 151,184, 213,184, 225,193, 213,203)
    $g.FillRectangle([Drawing.Brushes]::Black,159,181,5,25)
    $g.FillRectangle([Drawing.Brushes]::Black,174,181,5,25)
}

Paint-Icon 'flame' {
    Poly $base @(29,119, 52,100, 166,100, 178,111, 212,111, 212,134, 174,134, 161,146, 94,146, 82,164, 49,164, 55,140, 29,140)
    $g.FillRectangle($base, 113, 146, 18, 26)
    Poly $mark @(155,31, 158,51, 181,70, 185,86, 176,100, 145,100, 135,88, 136,70, 143,78, 150,66)
    Poly ([Drawing.Brushes]::Black) @(159,72, 169,87, 166,94, 155,94, 151,87)
    Poly $base @(34,174, 71,174, 80,184, 80,215, 25,215, 25,184)
    $g.FillRectangle($base, 40, 165, 24, 9)
    Poly $mark @(83,181, 104,181, 104,165, 113,165, 113,191, 83,191)
    $g.FillRectangle($mark, 39, 186, 8, 18)
    $g.FillRectangle($mark, 58, 186, 8, 18)
}

Paint-Icon 'type2' {
    Poly $base @(33,126, 52,106, 171,60, 188,72, 205,111, 191,128, 75,173, 48,168)
    Poly ([Drawing.Brushes]::Black) @(167,78, 175,75, 189,109, 181,113)
    Poly $base @(82,163, 101,155, 111,186, 92,194)
    Poly $mark @(45,77, 67,77, 67,88, 56,88, 56,103, 45,103)
    Poly $mark @(121,34, 144,34, 144,59, 133,59, 133,45, 121,45)
    foreach ($p in @(@(160,85),@(169,105),@(143,92),@(152,112))) {
        $g.FillEllipse($mark, $p[0], $p[1], 10, 10)
    }
    Poly $mark @(139,182, 171,170, 166,185, 194,175, 191,185, 150,202)
}

Paint-Icon 'smart' {
    Poly $base @(27,121, 45,104, 151,64, 172,75, 187,109, 175,124, 69,165, 42,163)
    Poly $base @(79,158, 96,151, 106,182, 87,189)
    Poly $base @(179,148, 214,148, 224,160, 224,214, 169,214, 169,160)
    $g.FillRectangle($mark,181,161,9,36)
    $g.FillRectangle($mark,202,161,9,36)
    Poly $mark @(116,35, 131,35, 131,47, 123,47, 123,58, 112,58, 112,42)
    Poly $mark @(177,35, 192,35, 198,42, 198,58, 187,58, 187,47, 177,47)
    Poly $mark @(144,30, 155,30, 155,42, 144,42)
    Poly $mark @(149,50, 159,59, 155,70, 144,65)
    Poly $mark @(111,189, 146,189, 146,176, 157,176, 157,200, 111,200)
}

Paint-Icon 'tv' {
    Poly $base @(34,116, 52,99, 155,63, 174,73, 187,105, 175,119, 74,156, 47,155)
    Poly $base @(81,150, 100,144, 111,175, 92,182)
    Poly $mark @(62,40, 98,40, 108,50, 108,70, 94,75, 94,52, 62,52)
    Poly $base @(133,150, 219,150, 219,212, 133,212)
    $g.FillRectangle([Drawing.Brushes]::Black,143,160,66,42)
    $g.FillRectangle($mark,171,164,9,34)
    $g.FillRectangle($mark,149,177,54,9)
    Poly $mark @(122,117, 146,126, 139,136, 112,126)
    $g.FillRectangle($base,160,216,34,9)
}

Paint-Icon 'sky' {
    Poly $base @(40,126, 57,111, 135,82, 151,91, 164,122, 153,136, 77,164, 49,161)
    Poly $base @(82,157, 100,151, 111,181, 93,188)
    Poly $base @(179,159, 218,159, 225,170, 225,216, 171,216, 171,170)
    $g.FillRectangle($mark,183,171,9,30)
    $g.FillRectangle($mark,204,171,9,30)
    Poly $mark @(166,114, 159,68, 146,74, 160,39, 185,68, 172,67, 178,113)
    Poly $mark @(190,115, 198,92, 190,88, 214,77, 217,103, 209,99, 201,120)
    Poly $mark @(126,48, 126,62, 108,67, 108,57)
    Poly $mark @(98,67, 98,79, 83,83, 83,73)
}

Paint-Icon 'clearance' {
    Poly $base @(48,35, 63,35, 89,100, 79,115, 61,103)
    Poly $base @(188,35, 203,35, 191,103, 173,115, 163,100)
    foreach ($x in @(76,107,138,169)) {
        Poly $mark @($x,126, ($x+12),126, ($x+12),148, ($x+18),146, ($x+6),169, ($x-6),146, $x,148)
    }
    Poly $base @(33,213, 49,191, 66,182, 90,184, 110,198, 143,198, 165,183, 189,183, 210,195, 224,213)
    $g.FillEllipse([Drawing.Brushes]::Black,68,198,32,16)
    $g.FillEllipse([Drawing.Brushes]::Black,155,198,32,16)
    Poly $mark @(108,58, 128,71, 148,58, 148,71, 128,85, 108,71)
}

Paint-Icon 'reserve' {
    Poly $base @(71,53, 90,37, 166,37, 185,53, 185,202, 168,219, 88,219, 71,202)
    $g.FillRectangle([Drawing.Brushes]::Black,88,56,80,143)
    Poly $mark @(49,72, 60,65, 78,65, 78,175, 67,183, 49,183)
    Poly $mark @(178,65, 196,65, 207,72, 207,183, 189,183, 178,175)
    $g.FillRectangle($base,99,76,58,13)
    $g.FillRectangle($base,99,166,58,13)
    Poly $mark @(101,115, 128,96, 155,115, 155,126, 128,108, 101,126)
    Poly $mark @(101,143, 128,162, 155,143, 155,132, 128,150, 101,132)
}

Paint-Icon 'axd2' {
    foreach ($x in @(66,190)) {
        Poly $base @(($x-39),69, ($x+39),69, ($x+45),80, ($x+11),91, ($x+11),110, ($x-11),110, ($x-11),91, ($x-45),80)
        $g.FillRectangle($base,$x-42,57,28,8)
        $g.FillRectangle($base,$x+14,57,28,8)
        $g.FillEllipse($mark,$x-10,76,20,20)
    }
    Poly $mark @(77,126, 112,152, 105,161, 71,136)
    Poly $mark @(179,126, 185,136, 151,161, 144,152)
    Poly $base @(105,178, 113,162, 143,162, 151,178, 151,214, 105,214)
    Poly $mark @(115,142, 128,132, 141,142, 141,152, 128,160, 115,152)
    Poly $mark @(119,178, 137,178, 137,199, 119,199)
}

if ($Names.Count -gt 0) {
    $preview = [Drawing.Bitmap]::new(112 * $Names.Count, 200)
    $g = [Drawing.Graphics]::FromImage($preview)
    $g.Clear([Drawing.Color]::FromArgb(18,22,25))
    for ($i=0; $i -lt $Names.Count; ++$i) {
        $mask = [Drawing.Bitmap]::new((Join-Path $art ($Names[$i]+'.png')))
        for ($y=0; $y -lt 256; ++$y) { for ($x=0; $x -lt 256; ++$x) {
            $p = $mask.GetPixel($x,$y)
            $color = if ($Names[$i] -eq 'clearance') { @(255,96,77) } else { @(92,191,255) }
            $r = [int][Math]::Min(255, $p.R * $color[0] / 255 + $p.G)
            $v = [int][Math]::Min(255, $p.R * $color[1] / 255 + $p.G)
            $b = [int][Math]::Min(255, $p.R * $color[2] / 255 + $p.G)
            $mask.SetPixel($x,$y,[Drawing.Color]::FromArgb([Math]::Max($p.R,$p.G),$r,$v,$b))
        } }
        $g.DrawImage($mask,112*$i+8,8,96,96)
        $g.DrawImage($mask,112*$i+16,112,40,40)
        $g.DrawImage($mask,112*$i+68,118,28,28)
        $g.DrawString($Names[$i],[Drawing.SystemFonts]::DefaultFont,[Drawing.Brushes]::White,112*$i+12,170)
        $mask.Dispose()
    }
    $preview.Save((Join-Path $art 'icons-preview.png'),[Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose();$preview.Dispose()
}
