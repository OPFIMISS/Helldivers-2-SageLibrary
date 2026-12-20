# Skill 索引

先按任务选入口，再读所需专题，不需要通读所有 Skill。文档中的历史成功、离线检查和本轮未实测改动分别看待。

按中文问题、错误原文或函数符号检索，使用[代码与故障查询](../docs/code-search.md)。`search --sources` 直接找源码，`packet` 按任务导出原文件及片段；不需要资源迁移助手，不必先翻整份文档。

[本机开发索引](../docs/hellforge-index.md)可从 SDK 声明定位实际调用，再查 unit 骨骼、资源引用和补丁来源。

查完整声明、字段偏移、SDK 依赖时用 `hf.py sdk` 与 `hf.py needs`。新建 SDK20 工程或复用事件、资源包、任务计时器时查 [SageKit 前置库](../sagekit/README.md)。

复现旧问题或收到玩家口语描述时，用 [需求与验收](../docs/player-workflow.md) 的 `hf.py brief` 查已知误判、源码位置、适用测试及实机缺口。

## 开发入口

| 任务 | Skill |
| --- | --- |
| 新增战备、武器、原生行为与界面 | [战略配备](helldivers2-hellforge-stratagem/SKILL.md) |
| 空投拾取安装、不占背包槽的身体能力 | [独立模块](helldivers2-hellforge-modules/SKILL.md) |
| Lua 加载、HUD、事件与 MDL 迁移 | [Lua MOD](helldivers2-lua-mod/SKILL.md) |
| 武器与背包模型、骨架和补丁制作 | [资源制作](helldivers2-hellforge04-assets/SKILL.md) |

## 框架、容量与迁移

| 问题或目标 | 资料 |
| --- | --- |
| 战备、武器、实体、弹丸和伤害的新增前容量核对；扩容与分类回退 | [容量扩展](helldivers2-hellforge-stratagem/references/hellforge04-capacity.md) |
| MDL 到 BSL/HellForge；Data Hub、像素 HUD 和落地恢复越界 | [迁移记录](helldivers2-lua-mod/references/MDL_TO_HELLFORGE.md) · [桥接与保护源码](helldivers2-lua-mod/assets/mdl-hellforge/) |
| 本机 SDK 声明、框架/引擎/构建区分，快速找真实函数 | [接口查询](../docs/code-search.md#直接找本机接口) |
| HellForge 0.5 与其他 MOD 的迁移记录和待实测项目 | [0.5 迁移研究](helldivers2-hellforge-stratagem/references/hellforge05-migration.md) · [当前清单](helldivers2-hellforge-stratagem/references/hellforge05-current-checklist.md) |
| 0.5搬移玩家布局、弹链背包／机甲组件表满、编辑器动态中文与训练场 | [运行补修](helldivers2-hellforge-stratagem/references/hellforge05-runtime-repairs.md) |
| 官服素材迁移、切变案例、依赖图与工具设计 | [资源迁移助手方案](../docs/resource-migration-assistant-plan.md) · [切变实施步骤](../docs/shear-migration-walkthrough.md) |
| 原生注册、载荷、行为和构建 | [实现与注册](helldivers2-hellforge-stratagem/references/implementation.md) |
| 零次数、共享组件未知、小表满与延迟字段失败 | [注册失败分层](helldivers2-hellforge-stratagem/references/registration-failures.md) |
| gameplay/HUD/settings拆分与局部失败边界 | [故障隔离](helldivers2-hellforge-stratagem/references/failure-isolation.md) |
| 资源哈希、弹丸、伤害、普通与耐久伤害 | [武器字段](helldivers2-lua-mod/references/WEAPON_FIELDS.md) |

## 武器、导弹与投送

| 问题或目标 | 资料 |
| --- | --- |
| SEAF 支援、直射火箭、飞矛距离与已实测路径 | [0.4 实现记录](helldivers2-hellforge-stratagem/references/hellforge04-verified.md) |
| GMod/COD13 武器下载、转换、骨架与军械库预览 | [模型转换流程与原创工具](helldivers2-hellforge04-assets/references/gmod-cod-weapon-conversion.md) |
| 飞矛式目标点、部位锁定、持续跟踪与火箭 HUD | [原生锁定](helldivers2-hellforge-stratagem/references/native-spear-rockets.md) |
| 电视弹镜头接管、输入释放与高低速 | [摄像头生命周期](helldivers2-hellforge-stratagem/references/tv-missile-camera.md) |
| AC130 变成电磁打击、接管失败或倒计时重复 | [炮艇生命周期](helldivers2-hellforge-stratagem/references/ac130-lifecycle.md) |
| 背包已装备却不能射击、资源加载卡住 | [弹链兵装初始化](helldivers2-hellforge-stratagem/references/composite-belt-weapons.md) |
| 电弧回流、尸体/植物过滤、霰弹扣弹 | [电弧与弹丸回调](helldivers2-hellforge-stratagem/references/composite-06-arcs-and-flak.md) |
| 长按 R 模式菜单、射速调节共存、启动排障 | [原生模式菜单](helldivers2-hellforge-stratagem/references/native-modes-08-pitfalls.md) |
| 日珥附着爆破、离子主武器与图标 | [离子武器](helldivers2-hellforge-stratagem/references/ion-primaries-and-icons.md) |
| 寒霜减速、冻结与状态实例；黑洞引力队列与生命周期 | [寒霜控制](helldivers2-hellforge-stratagem/references/frost-control.md) · [引力审计](helldivers2-hellforge-stratagem/references/gravity-lifecycle.md) |
| 奇点、吸积盘、折射、坍缩和离线预览 | [黑洞特效与素材](helldivers2-hellforge-stratagem/assets/singularity/README.md) |

## 模块、外观与 HUD

| 问题或目标 | 资料 |
| --- | --- |
| 拾取后安装模块、释放背包位与原生回收 | [安装与生命周期](helldivers2-hellforge-modules/references/installation.md) |
| 模块共存、附件与联机边界 | [模块扩展](helldivers2-hellforge-modules/references/extensions.md) |
| 原生跳包起飞、落地骨骼、制动与背包模型抽搐 | [跳包生命周期](helldivers2-hellforge-modules/references/native-jump-pack.md) |
| 迷彩消耗和恢复随移动速度变化 | [速度与能量](helldivers2-hellforge-modules/references/movement-energy.md) |
| 外骨骼移速、减速减免和通用装填加速 | [外骨骼原生倍率](helldivers2-hellforge-modules/references/exoskeleton.md) |
| 定向护盾0次、签名与组件194共享索引拒绝 | [护盾拒绝链](helldivers2-hellforge-modules/references/directional-shield.md) |
| 隐身多出十字人形、材质错误、背包永久隐藏 | [骨骼折射与恢复](helldivers2-hellforge-stratagem/references/skinned-refraction.md) |
| 原版战备 HUD 消失、Ctrl + Q / E 翻页、地质调查仪与任务轮盘筛选 | [原生战备分页](helldivers2-hellforge-stratagem/references/stratagem-pages.md) |
| 常驻 HUD、独立 UI 世界和像素数字 | [Lua HUD](helldivers2-hellforge-stratagem/references/native-lua-hud.md) |
| 汉字变问号、字体字表缺字 | [原生字体](helldivers2-hellforge-stratagem/references/native-font-glyphs.md) |
| 原版风格战备图标、名称和说明 | [图标与文案](helldivers2-hellforge-stratagem/references/presentation.md) |

## 其他 MOD 兼容与旧资料

| 问题或目标 | 资料 |
| --- | --- |
| BFV 击杀无声、F9 设置与音库注册 | [BFV 音频与设置](helldivers2-lua-mod/references/BFV_HELLFORGE_AUDIO.md) |
| 自制战备击杀不显示武器名称 | [BFV 来源与中文目录](helldivers2-lua-mod/references/BFV_CUSTOM_SOURCES.md) |
| 奇点、疫幕等特殊武器在舰船训练场失效 | [训练场战斗入口](helldivers2-hellforge-stratagem/references/firing-range-combat.md) |
| HP HUD+ 攻击不显示，标记才显示 | [血条分类与缓存](helldivers2-lua-mod/references/HP_HUD_FIX.md) |
| 多倍刷怪增援太少、保护过严 | [刷怪容量与增援节奏](helldivers2-lua-mod/references/HELLFORGE_SPAWN_GUARD.md) |
| C4 背包储量与字段定位历史 | [C4 案例](helldivers2-lua-mod/references/C4_CASE.md) |
| 双重自由独立模式研究 | [DBS2 模式](helldivers2-lua-mod/references/DBS2_MODE.md) |
| 离线字段建库、CLI 与 MCP 查询 | [查询工具及原首页存档](../docs/field-query.md) |

## 后续归档

已有主题的修复直接更新对应文档和代码，不再往首页追加。新主题在所属 Skill 中增加专题，并在本索引加一行；只有 Skill 的使用条件或必需步骤改变时才改 `SKILL.md`。记录对应游戏构建与验证状态，避免把旧案例成功写成本轮已验证。
