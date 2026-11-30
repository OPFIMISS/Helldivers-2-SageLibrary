# 原生界面缺字

2026-11-30，HellForge0.4/SDK16，游戏25480438，MOD0.7。用户截图为`日?`与`潮?`，邻近中文正常。原生查询和arsenal.tsv都含正确UTF-8；简中font字表确实未收录珥U+73E5、汐U+6C50，但原始字体均有字形。此轮只完成离线补丁与预览，游戏内显示仍待用户测试。

## 分层判断

先比源码、原生字符串查询和最终截图。原文已经变成问号时查编码、截断、注册文本；原文正确而少数字显示问号时，再查实际界面的预生成font。不能从TTF含该字就推断界面能显示，也不要靠改名或加长标题掩盖缺字。

本构建简中档案为`09caa46bc556e38f`，两个font各2951字。粗体font为`E01B1C60BB279A7C`，纹理`1A87FA21DAFBD90E`；常规font为`FBB35BEE675F2295`，纹理`F14DAED0A7D38271`。粗体来自TTF资源`21F2A8DD4F9A80B6`，TTF载荷偏移16；常规来自raw-font资源`AE10E472CF0611D6`，sfnt偏移64，类型`05106B81DCD58A13`。常规字体是CFF轮廓，不能只读glyf表；使用fontTools的GlyphSet和BoundsPen。

## 小范围补字

font头88字节，计数在0x44，字符表偏移在0x48，后续表偏移在0x50。此处文件恰为`88 + n * 32`；先是n个u32码点，再是n个7浮点记录，依次为x、y、w、h、offsetX、offsetY、advance。遇到其他布局应停止，不能忽略额外字距表。每次追加要同时搬移记录表、更新计数和后续偏移。

原生纹理为2048×2304、DXGI28 RGBA，主部0xC0后为DDS/DX10头，像素在GPU部。font字号32、距离范围8像素。从**对应常规/粗体**原始字体提取轮廓，别用粗体代替常规。用原字符矩形建立占用图，保留间隔，只写空白区域；找不到空间就停止或另做受控图集扩展，不覆盖旧字符。

原矩形指标与字体边界的关系如下，s为字号除以unitsPerEm。

```text
w = ceil((xMax - xMin) * s + 8)
h = ceil((yMax - yMin) * s + 8)
offsetX = xMin * s - 4
offsetY = -h - 4 - yMin * s
advance = hmtx.advance * s
```

原图为多通道距离场，RGB中值与alpha的内外判定一致。新增两字使用相同范围的标量SDF，四通道相同，由原shader读取；不是把普通白字贴进距离场图集。保留原mip像素，只更新受新字影响的区域。生成工具为`assets/ion-primaries/build-ion-font-glyphs.py`，需要numpy、Pillow、fontTools、scipy。输入为本机导出的font、纹理主部、GPU部及原始字体；不含字体下载。

导出文件命名为`<资源名小写>.font`、`.texture`、`.texture.gpu`、`.ttf`或`.rawfont`。脚本输入此目录，输出`patched/`中的两个新font和两个新GPU部，原纹理主部不变。将四项资源用`ResourceArchive.Write(Dictionary<ResourceKey,ResourceParts>)`封包；font使用Hash("font")，纹理使用ResourceTypes.Texture，保持原资源名。输出到MOD的`data/09caa46bc556e38f.patch_0`及`.gpu_resources`，先确认没有其他同档案补丁冲突。

脚本检查原字符矩形的底层像素不变，并生成新增两字的可视预览。只需本次定向检查，不做全游戏哈希或字库重建。档案、原始字体、原图集及生成字形不上传Git，只归档自写脚本和配方。迁移新游戏构建时重新核对字表、字体和图集，已收录的字不重复追加。
