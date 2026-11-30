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

Paint-Icon 'exoskeleton' {
    Poly $base @(103,31, 153,31, 164,49, 154,73, 102,73, 92,49)
    Poly $base @(70,67, 94,78, 101,112, 90,150, 69,145, 78,109)
    Poly $base @(162,78, 186,67, 178,109, 187,145, 166,150, 155,112)
    Poly $base @(96,82, 160,82, 154,128, 143,142, 113,142, 102,128)
    Poly $base @(103,150, 123,154, 113,189, 107,223, 77,223, 79,209, 89,204, 91,178)
    Poly $base @(133,154, 153,150, 165,178, 167,204, 177,209, 179,223, 149,223, 143,189)
    $g.FillEllipse($mark,83,135,23,23)
    $g.FillEllipse($mark,150,135,23,23)
    $g.FillEllipse($mark,89,175,18,18)
    $g.FillEllipse($mark,149,175,18,18)
    Poly $mark @(130,88, 111,115, 127,115, 117,135, 145,105, 130,105, 143,88)
    $g.FillRectangle($mark,55,84,8,34)
    $g.FillRectangle($mark,193,84,8,34)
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

function Pack-Corner {
    Poly $base @(207,31,235,31,235,68,230,74,212,74,207,68)
    $g.FillRectangle([Drawing.Brushes]::Black,211,39,20,5)
    $g.FillRectangle([Drawing.Brushes]::Black,219,40,5,12)
}
function Launcher-Body([string]$kind) {
    # Native icon grammar: a recognisable side profile below the white munition.
    if($kind -eq 'tv') {
        Poly $base @(23,175,39,169,176,169,191,174,225,174,225,196,192,196,177,203,125,203,116,216,93,216,94,198,73,198,58,208,41,208,42,194,23,191)
        Poly $base @(68,158,102,158,111,164,111,168,64,168)
        $g.FillRectangle([Drawing.Brushes]::Black,75,161,21,5)
        $g.FillRectangle([Drawing.Brushes]::Black,202,179,5,16)
        Poly ([Drawing.Brushes]::Black) @(101,200,116,200,110,210,101,210)
    } elseif($kind -eq 'sky') {
        Poly $base @(24,175,47,167,182,167,195,174,228,174,233,181,233,195,226,203,182,203,170,208,123,208,115,221,95,221,95,202,72,202,56,213,36,213,39,198,24,196)
        $g.FillRectangle($base,79,157,52,7)
        foreach($x in @(181,195,209,223)){$g.FillRectangle([Drawing.Brushes]::Black,$x,174,4,24)}
        Poly ([Drawing.Brushes]::Black) @(104,204,118,204,112,214,104,214)
    } else {
        Poly $base @(24,176,36,169,180,169,191,173,226,173,226,198,179,198,174,205,130,205,119,219,99,219,98,202,78,202,62,213,41,213,44,197,24,194)
        Poly $base @(72,158,106,158,115,165,115,168,68,168)
        Poly ([Drawing.Brushes]::Black) @(106,202,123,202,115,212,107,212)
        $g.FillRectangle([Drawing.Brushes]::Black,197,173,5,25)
        $g.FillRectangle([Drawing.Brushes]::Black,208,173,4,25)
        $g.FillRectangle([Drawing.Brushes]::Black,177,183,49,4)
        if($kind -eq 'smart'){
            Poly $base @(122,153,155,153,161,158,161,165,122,165)
            $g.FillRectangle([Drawing.Brushes]::Black,128,156,25,4)
        }
    }
}
function Composite-Body([string]$kind) {
    if($kind -eq 'flame') {
        Poly $base @(18,184,34,174,65,174,73,165,132,165,141,175,210,175,210,183,237,183,237,192,210,192,210,200,142,200,126,208,112,208,107,220,93,220,90,201,69,201,55,211,35,207,36,196,18,194)
        Poly ([Drawing.Brushes]::Black) @(41,180,63,180,63,190,41,190)
        $g.FillRectangle([Drawing.Brushes]::Black,147,183,72,4)
        Poly $base @(42,164,70,164,70,171,42,171)
        Poly ([Drawing.Brushes]::Black) @(98,202,109,202,106,212,100,212)
    } elseif($kind -eq 'ripper') {
        Poly $base @(23,176,54,171,135,171,146,177,213,177,213,181,238,181,238,194,211,194,211,200,142,200,129,207,116,207,107,221,91,221,91,201,66,201,52,212,32,212,34,197,23,195)
        $g.FillRectangle($base,79,158,58,7)
        $g.FillRectangle($base,144,167,53,5)
        foreach($x in @(152,165,178,191)){$g.FillRectangle([Drawing.Brushes]::Black,$x,178,5,8)}
        $g.FillEllipse($base,66,195,24,22)
        Poly ([Drawing.Brushes]::Black) @(99,201,114,201,107,211,100,211)
    } else {
        Poly $base @(22,176,47,168,137,168,150,174,217,174,217,179,237,179,237,195,216,195,216,201,151,201,135,207,121,207,112,221,95,221,95,201,73,201,56,213,35,213,38,197,22,194)
        Poly $base @(72,157,106,157,114,162,114,166,69,166)
        foreach($x in @(155,170,185,200)){$g.FillRectangle([Drawing.Brushes]::Black,$x,175,5,25)}
        Poly ([Drawing.Brushes]::Black) @(103,202,118,202,111,212,104,212)
        if($kind -eq 'storm'){
            $g.FillRectangle($base,122,158,87,8)
            foreach($x in @(129,147,165,183)){$g.FillRectangle([Drawing.Brushes]::Black,$x,156,5,13)}
        }
    }
    Poly $base @(47,218,68,218,68,226,86,226,86,220,93,220,93,234,60,234,60,226,47,226)
}

Paint-Icon 'type2' {
    Launcher-Body 'type2'
    Poly $mark @(43,67,61,67,61,52,76,67,171,67,183,76,183,91,171,101,76,101,61,116,61,101,43,101)
    $g.FillRectangle([Drawing.Brushes]::Black,43,81,66,7)
    Poly $mark @(182,41,192,28,205,39,196,51,201,56,185,65,188,51,193,53)
}
Paint-Icon 'smart' {
    Launcher-Body 'smart';Pack-Corner
    Poly $mark @(37,65,56,65,56,49,71,65,163,65,176,73,176,88,163,99,71,99,56,114,56,99,37,99)
    $g.FillRectangle([Drawing.Brushes]::Black,38,79,59,7)
    $g.FillEllipse([Drawing.Brushes]::Black,153,72,13,13)
    Poly $mark @(83,35,99,35,99,42,90,42,90,51,83,51)
    Poly $mark @(145,35,161,35,161,51,154,51,154,42,145,42)
    Poly $mark @(83,114,90,114,90,123,99,123,99,130,83,130)
    Poly $mark @(154,114,161,114,161,130,145,130,145,123,154,123)
}
Paint-Icon 'tv' {
    Launcher-Body 'tv'
    Poly $mark @(34,66,54,66,54,51,70,66,152,66,167,74,167,89,152,99,70,99,54,115,54,99,34,99)
    $g.FillRectangle([Drawing.Brushes]::Black,35,80,66,7)
    Poly $mark @(179,91,192,91,192,75,237,75,237,119,192,119,192,103,179,103)
    $g.FillRectangle([Drawing.Brushes]::Black,200,82,29,29)
    $g.FillRectangle($mark,212,86,5,21)
    $g.FillRectangle($mark,204,94,21,5)
}
Paint-Icon 'sky' {
    Launcher-Body 'sky';Pack-Corner
    foreach($p in @(@(52,51),@(91,32),@(130,51))){
        $x=$p[0];$y=$p[1]
        Poly $mark @($x,$y,($x+10),($y+15),($x+10),($y+53),($x+16),($y+61),($x+16),($y+68),($x+3),($y+63),($x+3),($y+73),($x-3),($y+73),($x-3),($y+63),($x-16),($y+68),($x-16),($y+61),($x-10),($y+53),($x-10),($y+15))
    }
    Poly $mark @(166,64,178,64,178,94,184,94,172,110,160,94,166,94)
}
Paint-Icon 'thunder' {
    Composite-Body 'thunder';Pack-Corner
    Poly $mark @(41,80,99,80,99,70,118,86,99,102,99,92,41,92)
    Poly $mark @(155,31,126,77,146,77,119,130,183,66,157,66,178,31)
}
Paint-Icon 'storm' {
    Composite-Body 'storm';Pack-Corner
    Poly $mark @(96,28,70,69,90,69,64,124,124,64,102,64,121,28)
    Poly $mark @(158,43,135,78,152,78,130,122,181,72,163,72,180,43)
}
Paint-Icon 'flame' {
    Composite-Body 'flame';Pack-Corner
    Poly $mark @(118,26,119,55,141,75,147,97,138,116,124,124,100,119,86,103,87,86,100,67,101,88,112,78,118,59)
    Poly ([Drawing.Brushes]::Black) @(119,84,129,99,126,111,115,115,106,106,107,94,114,101)
}
Paint-Icon 'ripper' {
    Composite-Body 'ripper';Pack-Corner
    foreach($p in @(@(64,48),@(95,38),@(126,48),@(53,79),@(95,73),@(137,79),@(64,110),@(95,108),@(126,110))){
        $g.FillEllipse($mark,$p[0],$p[1],13,13)
    }
}
Paint-Icon 'optical' {
    Poly $base @(83,104,96,91,160,91,174,104,174,213,160,225,96,225,83,213)
    Poly $base @(67,120,77,111,77,210,67,203)
    Poly $base @(180,111,190,120,190,203,180,210)
    $g.FillRectangle($base,107,80,42,7)
    $g.FillRectangle([Drawing.Brushes]::Black,104,104,48,8)
    $g.FillRectangle([Drawing.Brushes]::Black,124,119,8,85)
    $g.FillRectangle($mark,102,126,10,60)
    $g.FillRectangle($mark,144,126,10,60)
    Poly $mark @(108,37,119,27,137,27,148,37,148,50,136,59,120,59,108,50)
    Poly $mark @(93,65,112,60,112,76,98,81,91,99,81,99,86,80)
    Poly $mark @(120,64,136,64,144,72,136,80,120,80)
    Poly $mark @(145,63,162,69,169,87,164,97,154,80,145,78)
    $g.FillRectangle($mark,175,51,12,7)
    $g.FillRectangle($mark,184,69,17,7)
    $g.FillRectangle($mark,194,88,10,7)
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
