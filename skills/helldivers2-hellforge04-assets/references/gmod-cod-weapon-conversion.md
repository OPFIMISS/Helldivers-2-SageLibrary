# GMod 工坊武器转入 HellForge

适用案例为工坊 2509111012 的 COD13 武器包、HellForge 0.4 / SDK16、游戏构建 25480438。
这是 MDL48/VVD4/VTX7 枪体转换流程，不是任意 Source 模型、动画或 Lua 插件的通用移植器。
2026-12-04 已下载、解码、生成原生资源并部署；第一人称、军械库、换弹的本轮实机效果尚未验收。

## 下载与版权

```powershell
steamcmd.exe +login anonymous +workshop_download_item 4000 2509111012 +quit
```

本机缓存为 `tools/steamcmd/steamapps/workshop/content/4000/2509111012/TFACODIW.gma`。
下载日志已记录 `Download item ... result : OK` 和 `Finished Workshop download job : No Error`。
随后出现的条目详情更新失败不代表素材下载失败，先检查 GMA 是否已经完整落盘，避免重复下载。
其他条目可能要求账号拥有对应游戏；不能把本次匿名成功外推到所有工坊。

只读 GMA 内的模型、贴图和材质定义，不运行插件附带的 Lua、DLL 或安装脚本。
本地转换不代表取得素材再发布许可。Git 只收原创转换脚本、构建代码和文档，
不收 GMA、MDL、VTF、转换几何、贴图、游戏资源或转换后的资源补丁。

## 两步转换

源码位于本 Skill 的 `scripts/cod-models.py` 和 `assets/cod-model-builder/`。
Python 需要 numpy、Pillow；C# 工具需要包含 UnitWriter、AnimationSet、ResourceArchive 的离线 HellForge.Core。
资源编码器可来自较新工具版，但游戏端 DLL 继续使用已安装的 0.4 SDK16，不能因此替换用户框架。

```powershell
py scripts/cod-models.py <TFACODIW.gma> --inspect
py scripts/cod-models.py <TFACODIW.gma> --out <mod>/art/cod-iw --convert rprevo dcm8 banshee mauler erad kbar32
dotnet run --project assets/cod-model-builder -p:HellForgeCore=<离线工具目录>/HellForge.Core.dll -- <游戏data目录> <mod目录>
```

示例构建器有六条明确映射，不会自动替所有武器选择供体。新增武器先修改 Specs，再转换对应文件。
GMA 内没有最初寻找的黑洞奇迹武器，不能因为包名是 COD13 就声称包含该枪。

| 私有武器 | Source 枪体 | 保留的原生骨架 |
| --- | --- | --- |
| 日珥 | RPR Evo | 焦土 |
| 潮汐 | DCM-8 | 焦土 |
| 奇点 | Banshee | 焦土 |
| 视点 | Mauler | 净化者 |
| 棱镜 | ERAD | 镰刀 |
| 寒霜 CR-40 | KBAR-32 | 焦土 |

## 几何与挂点

检查 MDL +8、VVD +8、VTX +16 的同一模型标识，避免网格与顶点数据串配。
必须应用 VVD fixup 和 VTX stripgroup 的原始顶点映射；直接拼 VTX 索引会造成破面。
默认只取每个 bodygroup 的 model0，排除 stencil、outline、glass_ads、holo、scopescreen、mag_alpha 等 Source 专用叠层。

Source +X 向前，HellForge +Y 向前、+Z 向上，单位为米；转换绕序并保持法线朝外。
以源模型实际 muzzle 对齐供体 attach_muzzle，不以包围盒端点猜测出膛位置。
保留供体完整 joint 表、薄哈希、父子关系、rest pose、bones、state_machine。
枪体绑定原生 root，弹匣顶点绑定 attach_mag；不导入 COD 手部骨骼。
COD 专用换弹动画没有移植，握持、瞄准和换弹沿用供体动作。

UnitWriter 需要关节局部坐标。把关节世界坐标直接写成局部坐标，会出现持枪看似正常、
军械库却没有模型或偏出画面的情况。先逆变换顶点，再保留原 render mesh 名称、LOD0..4 和阴影网格。
远景网格可用顶点聚类简化；不要在每帧动态转换或加载模型。

## 材质与部署

VTF 按实际格式解码，包含 DXT1/3/5、BC5；纹理长边限制 1024，避免一把主手增加数十 MB。
原生武器分区 LUT 材质不适合直接显示 COD 彩色贴图；用私有简单 PBR 材质，
接入独立 albedo、normal、MRA，并携带父材质及纹理依赖。
physics 只改身份引用 +8、+0x38、+0x40，不全局替换原资源名。

军械库预览先于武器配装资源加载。把私有 unit/physics、材质及依赖放入实际启动档案
`9ba626afa44a3aa3.patch_8`，不能只放在作战装备档案里。
还要同步后续装备档案内同名 unit/physics；否则后加载的旧占位副本会覆盖正确模型。
示例构建器会做这两件事，只同步 Specs 中列出的武器，不重写无关资源。

0.10.9补充：持枪正常但军械库缺失仍可能是预览世界依赖不完整，不能把网格顺序修正当作已经解决。私有unit还引用`+8`的bones和`+0x20`的state_machine；需要在预览档案中提供。材质依赖要递归包括父材质及其默认纹理，不能只检查子材质直接引用的贴图。本轮补丁已在本机重建，未得到军械库实际恢复的确认。日志中原生loadout预览重复fallback返回空值也需分开排查，不能由这个日志直接推出骨架缺失就是唯一原因。

只复制运行需要的 data 补丁及配套 GPU/stream；不把工坊包、离线工具和 art 中间文件放进安装包。
改已有 unit 的模型不增加武器注册；新增寒霜则另增 1 武器、1 弹丸和 5 伤害类型，
必须重新核对容量，不能沿用纯模型替换时的“增量为零”。

## 最小验收

2026-12-11用户确认独立切变军械库可显示整枪，同批潮汐仍只显示附件。后续用[切变完整实体与预览复盘](../../helldivers2-hellforge-stratagem/references/shear-native-preview.md)对照预览加载、目录绑定和主体装配；尚未据此修复COD武器，不将这个成功案例当作所有自定义模型已验证。

离线只检查模型身份、索引范围、资源依赖和编码结果，不反复计算全盘哈希。
实机关注军械库、第一人称、枪口、持枪、弹匣和 LOD 是否正确。
在用户未授权启动游戏时，不启动；明确交代实机未验收。
