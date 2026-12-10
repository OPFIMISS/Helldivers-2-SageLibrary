# 切变：完整原生实体与军械库预览

记录日期为2026-12-11。目标为 HellForge 0.5 / SDK20 / 游戏构建25480438，应用源码806685d8，引擎发行提交2436b974。独立切变MOD为 `opfimiss.migration-shear` 0.1.6。

## 用户实际确认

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
