# 切变：完整原生实体与军械库预览

记录日期为2026-12-11。目标为 HellForge 0.5 / SDK20 / 游戏构建25480438，应用源码806685d8，引擎发行提交2436b974。独立切变MOD为 `opfimiss.migration-shear` 0.1.6。

## IW Field Visuals 1.9.1 Tide：全部主手恢复（2026-12-13）

用户确认 1.9.1 修复全部主手，包括 ION-22 潮汐。组合为 HellForge 0.5 / SDK20 / 25480438、Field Support 0.12.6，IW 在本体上方。不要叠加旧版 1.4 或失败的 1.5-test；1.4 和 1.9.1 的清单 ID 都是 `local.iw-field-visuals-v13`。旧试修放大包围盒并重命名材质后仍只显示附件。

### 潮汐需要比对两条 Unit

在 `mods/IW-Field-Visuals-1.9.1/data/9ba626afa44a3aa3.patch_0` 中找到七条 Unit，对应六种外观。运行日志 `liuli/field_support/ions/tide` 指向 `a8bd18692780ec48`；额外一条 `fc15ad5df4158f4a` 不出现在该注册日志中。两条主记录均为 8432 字节，GPU 段均为 3885542 字节且逐字节相同。主记录只有 `0x20..0x27` 八个字节不同：前者的状态机引用为 `eea5e3cef1e12c14`，后者为零。`c51f160470b34ae3.patch_0` 只有前者，不能对所有归档一律清空状态机。字段依据：`development/Field-Support-0.4/research/package-probe/CodWeaponAssets.cs` 的 `RepairPreviews` 对 +0x20 读取 `ResourceTypes.StateMachine`。

复查时用 `hd2_archive.read_archive` 分别读归档与配套 GPU 文件，按 `(0xe0a48d0be9a7453f, 完整ID)` 取 `(main,gpu)`。先检查同几何的第二个资源键，再比较主记录差异、状态机、材质表和骨架。不要仅搜索战备注册的 ID，也不要把潮汐的第二个 ID 套给其他模型。实测通过的是整个包，尚未拆包验证第二条记录或零状态机单独是否足够。

### 材质和来源

群友说明来源为 H3VR 模组；旧 GMOD 转换记录不能当作此包的生成过程。`hellforge-data.json` 包含材质 `7712ee7808e0ec50`、五张 `DCM80.png` 至 `DCM84.png`（BC1 albedo）、共用 `normal.png`（BC5）及 `mra.png`（RGBA8）。成品材质的父引用和底色、法线、MRA 纹理 ID 与配方对应；不能仅据外观认定是贴花通道。不提交第三方贴图、模型或游戏资源。

## ARX-35 视点：手持正常、军械库仅剩附件（2026-12-13）

HellForge 0.5 / SDK20 / 25480438，先进智能战备 0.12.6。用户截图确认 ARX-35 卡片和右侧大预览都能显示主体。截图同页仍有仅显示附件的卡片，不能据此判定六件全部通过，也没有单独验证瞄具贴合或停用补丁后的结果。

对照物：`mods/IW-Field-Visuals-1.3/hellforge-mod.json` 实际版本 1.4.0，ID `local.iw-field-visuals-v13`，在启动器排在 Field Support 上方。只有四对 patch 和 gpu_resources，未附 DLL、Lua 或生成脚本。它覆盖现有 Unit、Material、Texture，不新增玩法注册。保留原版或本体的附件记录不代表瞄具自动贴合新模型。

### 能复查的差异

1. `mod-liuli.field-support.log` 搜 `liuli/field_support/viewpoint/rifle`：原始 donor `eea5e3cef1e12c14`，注册后实际 Unit 为 `86119fddce30c7bb`。查包使用后者，不能只搜 donor、短 ID 或中文名。
2. 本体 `9ba626afa44a3aa3.patch_8` 和 `c51f160470b34ae3.patch_7` 已有这个 Unit，主记录均为 12,112 字节，GPU 段均为 4,463,696 字节。IW 在两个同名归档各自的 `.patch_0` 中写回同 ID，主记录均为 8,352 字节，GPU 段均为 3,213,924 字节。不是只改了名称、优先级或补一个缺失 ID。长度相同不代表字节相同；缩小体积也不是修复标准。
3. IW 的四个归档按 `9ba626afa44a3aa3`、`c51f160470b34ae3`、`6db0c562c2bc10b3`、`007e093ca718ca1a` 分别含 6、4、1、1 个 Unit，去重后 6 个。不能把 12 条记录算成 12 个模型。核对工具：`development/hd2runtime-source/HD2Runtime-master/sdk/tools/hd2_archive.py` 的 `<7Q6I` 条目布局和 `hd2_model.py` 的 `UNIT_TYPE`。按归档、类型、完整 ID 同时匹配，大小读条目内的 +56 和 +64，不比较整个文件大小。

### 下次排查顺序

先分开记录手持、列表卡片、大预览和附件位置。只剩附件时，先查最终生效的主体 Unit、配套 GPU 数据、材质与贴图引用，逐包比对同 ID 的覆盖顺序；不要先重写 DLL、改武器注册或反复追加加载请求。保留原始包，以独立高优先级补丁做对照，不直接修改游戏已部署的硬链接。

要定位具体字段，固定同一档案、配装、加载顺序和本体，先做 IW 开关对照；再分别测试两个归档，再按依赖拆分模型与材质。Unit 与匹配的 GPU 段必须成对，先确认材质 ID 可解析。只有模型组单独成立时才比较网格、LOD、可见性及包围盒。未做这些对照前，不能断言具体是哪个字段、哪个归档或 stream 布局导致。瞄具悬空单独查挂点与模型相对位置。

## 切变：此前用户实际确认

用户确认切变音效、过热射击正常；随后截图中，LAS-22切变的卡片与右侧军械库预览均能显示整枪。同批截图中，ION-22潮汐仅显示瞄具、枪托、散热器等附件，主体缺失。切变提供了可对照的成功案例，不能据此宣称先进智能战备的军械库模型已经修好。

诱饵手枪仍表现为命中即爆炸、类似榴弹手枪。上一轮弹丸指定、附件清理和命中队列改动没有解决用户实际遇到的问题，后续不能继续写成“已经修复”。

## 最终实现与失败路径

| 对象 | 已采用的做法及依据 |
| --- | --- |
| 游戏武器实体 | `HfWeapon.base=HF_ITEM_LAS22_SHEAR`（0x7DE53646），直接注册完整原生切变；原生实体为0x7E3145A5BAA4B948。保留Targeting、Beam、Heat、模型、原生网络类型及加载包。 |
| 私有模型入口 | `w.unit="opfimiss/migration/shear/weapon"`，配套资源配方提供私有模型及其依赖。设置一个unit路径本身不保证预览完整。 |
| 后端目录 | 原生隐藏切变没有完整的后端目录入口。仅对本MOD指定条目借用镰刀目录、库存和熟练度，游戏侧仍使用切变原生实体；没有把镰刀实体当成切变。 |
| 快热散热器 | 独立注册配件并绑定武器；组件就绪后保留熟练度1855376769，在槽5设置私有快热配件。后端配件库存与熟练度奖励均需补齐。 |
| 资源闭包 | 常驻资源配方由74项增加到190项，继续追踪跨档案资源标识；不能只复制unit和physics就判为资源齐全。 |
| 旧失败实现 | 镰刀为基底再复制部分Beam/Heat记录，无法补齐切变组件和网络类型。一次整组复制还因不可访问的持握记录而全部中止。 |
| 崩溃依据 | 会话c0d017cf7f6a498587154464acd32b7e中的game.dll+0x119e3d6访问失败的WeaponTargeting索引。原生切变额外包含TargetingComponentData（组件234、64字节）；崩溃查询的运行记录步长为0xD0，两者不可混为同一结构。 |

不要把上表的模型恢复归因于某一个单独字段。当前成功版本同时改变了基底实体、资源闭包和后端目录绑定，没有逐项独立实测排除其他因素。

## 可直接定位的源码

作者工作区的真实文件如下；本仓库不打包游戏模型、音库或个人日志。

| 文件 | 要读取的入口 |
| --- | --- |
| `mods/LAS22-Shear-0.1.1/src/migration_shear.c` | `hellforge_mod_init`、`ShearReady`；完整原生基底及配件默认值。 |
| `mods/LAS22-Shear-0.1.1/src/shear_attachment.h` | 私有快热配件与原生配件记录的绑定。 |
| `mods/LAS22-Shear-0.1.1/hellforge-data.json` | 私有模型和常驻资源配方。 |
| `development/Shear-Research/Program.cs` | 从实际档案收集依赖与生成配方。 |
| `temp/hellforge05-source/HellForge-806685d8/src/HellForge.LocalBackend/RegisteredItems.cs` | `Read`中限定MOD和物品的目录映射、`AddAttachmentRewards`。 |
| `development/HellForge.ResourceMigration/Templates/shear.c` | 迁移助手的切变生成模板；助手与SageLibrary各自独立运行。 |

## 后续军械库排查顺序

1. 先区分整枪缺失、只有附件、问号模型、完全空白。记录具体武器，分别对比军械库预览与任务手持模型。
2. 用成功切变对照目标武器的后端目录、LoadoutPackage、WeaponCustomization、Unit、Attachable及预览加载入口，确认私有条目实际指向的实体，不能直接将后端目录借用的原型当作游戏实体。
3. 沿模型检查主体网格、挂点、bones、state_machine、材质父链、纹理和GPU/stream依赖；确认预览时已经驻留，且没有被后加载的同名占位资源覆盖。只显示附件时，还要检查主体部件的装配与定制记录。
4. COD换模还有原生骨架、关节局部坐标、LOD和包围盒差异，切变的原生模型成功不证明COD几何编码一定正确。参照[模型转换流程](../../helldivers2-hellforge04-assets/references/gmod-cod-weapon-conversion.md)。
5. 先修一把作为样本，确认整枪和附件、手持、瞄准与枪口正常后，再复用至相同路径的武器。此次只记录方案，没有修改这些武器。

## 部署经验

修改后端必须配套构建会话程序，保留正式BackendPin绑定，并同步engine.json对应条目。只换后端曾导致 `backendPin=refused`，游戏启动前即失败。对实际安装目录计算绑定，不能将带PDB的发布临时目录结果用于只有EXE的安装目录。

智能战备分享包也不自动包含本机加载器组件扩容。先核对引擎版本和实际容量报错，再决定是否需要补修；不能把所有无法射击的现象都归为容量。该加载器补修与切变所需的后端/会话配套修改是两件事。

下一轮需求见[待办](../../../docs/next-session-todo.md)。
