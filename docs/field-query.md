# 离线字段查询工具（原首页存档）

本文保留原首页的用法及历史记录。当前导航见 [Skill 索引](../skills/README.md)，下方命令在仓库根目录执行。

[English](field-query-en.md) · [Bingus Shared Loader](https://github.com/CowboyBingus/BingusSharedLoader)

面向 AI/模组作者的**轻量、只读**绝地潜兵 2 字段查询工具：一次建立 SQLite 本地索引，之后通过命令行 JSON 或 MCP 工具搜索资源名、64 位资源哈希、伤害 ID、弹丸 ID。**无需运行游戏即可查询已有的解码文件；不附带游戏数据，不会解密/解封装新游戏文件，不会写游戏进程，也不会凭字段名猜测功能。** Python 3.10+；CLI 仅依赖标准库。

> **MOD 前置：**使用本工具查询数据**不需要**安装 Bingus；若根据结果编写/运行本项目所研究的 Lua MOD，则需要 [BingusSharedLoader](https://github.com/CowboyBingus/BingusSharedLoader) 作为前置框架。该框架负责加载 Lua，**不提供万能字段搜索 API**。务必遵守所用框架的对应版本和游戏版本要求。

## 静态数值与弹头：双重自由示例

**独立冲锋枪模式尚在研究，未包含在四发包中**：仅改射速/开火枚举不能生成独立 15 发弹匣。当前版双重自由和司炉者都有下挂骨骼，但仍需验证下挂实体的绑定、切换逻辑与联机同步；不可把模型插槽当成已实现的模式。

对自行提取的已解码实体文件建库后运行 `python sagelib.py search 0x72170A55A1F37FF1`。已核验版本的 `WeaponRoundsComponentData` 映射位于 624，值 8 是**记录索引，不是弹容量**；数据从 800 开始，记录步长 136，目标记录从 `800 + 8 * 136 = 1888` 开始。记录 +72 是 float32 弹容量 2.0，+76 是第二容量 0.0，+80/+84 是备弹/补给 40/40。改为四发只修改 float32 的 `00000040→00008040`。查询的版本证据需要核对本机 EXE/DLL SHA；**新补丁的游戏效果尚未实测**。

`python sagelib.py search damage:206` 可查伤害、耐伤、穿甲和拆毁；`python sagelib.py search projectile:96` 可查弹头速度、关联伤害 ID 和碰撞爆炸。资源 hash、伤害 ID、弹头 ID 不可混用；先确认实体绑定及弹丸是否被其他武器共用。C4 `DepositComponentData` 的整型 6/6/3、步枪 `WeaponMagazineComponentData` 的整型弹匣配置，均不适用于本例浮点容量。

## 立即使用

准备**自行合法获取的、已解码**游戏数据：实体文件（例如 Filediver 导出的明文 LDLD 数据，原始字节或 gzip）、可选伤害文件、弹丸表、资源名表和类型名表。[Filediver](https://github.com/xypwn/filediver) 是可研究的资源提取工具；提取成功并不意味着某文件已解码，也不意味着字段语义已证明。输入均为用户本机文件，仓库不包含游戏文件。

### 三步教程：按 ID 查 C4 背包

以下命令在 **PowerShell** 中运行。先克隆仓库、进入目录；把示例文件路径替换成你自己已经解码的实体文件路径。文件不存在或仍是游戏封装数据时，`build` 会报错，而不是凭空生成字段。

```powershell
git clone git@github.com:OPFIMISS/Helldivers-2-SageLibrary.git
cd Helldivers-2-SageLibrary
python sagelib.py build --entities "C:\data\generated_entities.decoded.gz" --source historical
python sagelib.py search 0x2A18F81C44A26771
```

示例 ID `0x2A18F81C44A26771` 是 C4 **背包资源哈希**，不是伤害 ID。最后一条命令会返回 JSON；其中相关字段示例如下（仅摘录，实际输出还包含源文件 SHA-256）：

```json
{
  "evidence": "historical_not_current",
  "results": [{
    "table_name": "DepositComponentData",
    "record_index": 10,
    "record_offset": 2448,
    "fields": {"starting": 6, "maximum": 6, "refill": 3}
  }]
}
```

`historical_not_current` 表示这是**历史解码文件中的值，不保证等于当前游戏版本**。如有逐行资源名的 `cracked.txt`，可在建库命令后加 `--names "C:\data\cracked.txt"`，然后直接运行 `python sagelib.py search c4_charge_backpack`。换一个查询目标无需重新建库；例如提供解码伤害文件建库后，用 `python sagelib.py search damage:206` 查该**伤害 ID** 的数值，弹丸 ID 则用 `projectile:96`。若要核对游戏更新后的值，请看下方“游戏更新与证据等级”。

### 更多输入：伤害和弹丸

```powershell
python sagelib.py build --entities "C:\data\generated_entities.decoded.gz" --damage "C:\data\generated_damage_settings.decoded.dl_bin" --projectiles "C:\data\ProjectileSettings.bin" --names "C:\data\cracked.txt" --types "C:\data\dl_type_names.txt" --source historical
python sagelib.py search c4_charge_backpack
python sagelib.py search 0x2A18F81C44A26771
python sagelib.py search damage:206
python sagelib.py search projectile:96
```

只提供手头真实存在的输入即可，不要求五份文件齐全。可用 `--db C:\path\index.sqlite3` 自定义索引路径。名称表每行一个**原始资源路径**；没有名称表仍可按资源哈希搜索实体。支持的具体字段：`DepositComponentData` 的起始/上限/补给候选值、`WeaponReloadComponentData` 的 Ability ID/Duration、经自 ID 核对的伤害和弹丸记录。提供类型名表后，其余组件最多只返回 `candidate_mapping_only_unknown_layout` 资源关联候选，绝不把未知字节猜成数值字段。输出 JSON 包含证据等级、原始文件 SHA-256、行偏移和结果数量；JSON stdout 不混调试文字。

## 游戏更新与证据等级

| `evidence` | 含义 |
| --- | --- |
| `historical_not_current` | 输入标记为历史资料，即使游戏哈希相同也不能当作当前版实测。 |
| `matching_build_export_not_live` | 用户声明输入为同版运行时导出，且查询时本机 EXE/game.dll 哈希与建库时一致；**不是运行中实时读数**。 |
| `stale_game_build` | 本机游戏文件哈希与导出时不同；不得用旧偏移写游戏。 |
| `unverified_current_install` | 未提供/无法访问游戏安装目录，不能核对当前版本。 |

使用**一次性只读导出的、全部来自同一版游戏**的数据建库时，执行：

```powershell
python sagelib.py build --entities "C:\data\generated_entities.runtime.bin" --projectiles "C:\data\ProjectileSettings.bin" --names "C:\data\cracked.txt" --types "C:\data\dl_type_names.txt" --source runtime-export --game-root "E:\SteamLibrary\steamapps\common\Helldivers 2"
python sagelib.py search c4_charge_backpack --game-root "E:\SteamLibrary\steamapps\common\Helldivers 2"
```

`runtime-export` 是**建库者对输入来源的声明**，程序只核对文件指纹和游戏版本，无法独立证明该文件真来自进程；**不要混用历史资料与本版导出然后标成 runtime-export**。游戏更新后需要获取、核对新版解码数据或一次只读运行时导出，重建索引。本工具目前不自动解开 `data/game/generated_*.dl_bin` 的新封装，也不自动连接游戏；不声称能无条件获取所有最新版字段。

## MCP（可选）

先 `python -m pip install "mcp>=1.30,<2"`，再将运行命令 `python /path/to/Helldivers-2-SageLibrary/mcp_server.py` 配置到支持 stdio 的 MCP 客户端；服务器提供只读 `search_fields(query_text, limit=20)`。请设置环境变量 `SAGELIB_DB` 为已生成的 SQLite 索引绝对路径，`SAGELIB_GAME_ROOT` 为当前游戏安装根目录（如果有）；**MCP 查询不会读取任意客户端传来的路径，也不会改动游戏或重建索引**。不同客户端的配置文件格式可能不同。 当前 MCP 入口固定官方 SDK 1.x；SDK 2.x API 不兼容。

例如通用的 JSON 形态（按客户端格式调整）：

```json
{"mcpServers":{"helldivers2-sagelibrary":{"command":"python","args":["/absolute/path/Helldivers-2-SageLibrary/mcp_server.py"],"env":{"SAGELIB_DB":"/absolute/path/index.sqlite3","SAGELIB_GAME_ROOT":"/absolute/path/to/Helldivers 2"}}}}
```

## HellForge 原生战备与HUD经验

2026-11-30新增[0.6电弧、霰弹逐枪扣弹](../skills/helldivers2-hellforge-stratagem/references/composite-06-arcs-and-flak.md)和[BFV自制武器名称归属](../skills/helldivers2-lua-mod/references/BFV_CUSTOM_SOURCES.md)。容量v2另覆盖伤害64→512与弹链武器251的6槽瓶颈；附增量源码补丁。同步更新[0.5固定提交迁移评估](../skills/helldivers2-hellforge-stratagem/references/hellforge05-migration.md)，未执行框架升级，最新修正仍待游戏内验证。

新增[电视弹摄像头接管](../skills/helldivers2-hellforge-stratagem/references/tv-missile-camera.md)，记录渲染前重设镜头、独立心跳、实时相机句柄、输入释放及历史失败。2026-11-28用户确认接管正常；新加的Shift单击切换30/90米每秒仅通过编译与离线检查。附原生控制与Lua镜头源码片段。

新增[HellForge 0.4注册容量扩展](../skills/helldivers2-hellforge-stratagem/references/hellforge04-capacity.md)，记录战备48→96、弹丸64→128、实体与行为定义各64→256，以及菜单栈、异常展开和固定数组保护。附精确0.4基线的源码补丁，保留原网络位宽；编译和离线检查已通过，游戏内与联机仍待确认。

2026-11-28补充[飞矛原生锁定与中文火箭HUD](../skills/helldivers2-hellforge-stratagem/references/native-spear-rockets.md)，
记录目标句柄与骨骼节点、发射后持续跟踪、飞矛镜体、四角锁定框、常驻GUI和中文点阵生成。
用户已认可主要锁定、HUD位置和字体；空爆发射仍待这轮修正后的实测。
另收录[AC130呼叫与接管](../skills/helldivers2-hellforge-stratagem/references/ac130-lifecycle.md)、
[实际速度驱动迷彩能量](../skills/helldivers2-hellforge-modules/references/movement-energy.md)和
[刷怪保护过严](../skills/helldivers2-lua-mod/references/HELLFORGE_SPAWN_GUARD.md)。
示例仅含源码与字形生成算法，不发布游戏文件、内存镜像、DLL或系统字体。

[HellForge 战略配备 Skill](../skills/helldivers2-hellforge-stratagem/SKILL.md)收录0.4 / SDK16的原生战备注册、图标与简中文案，以及用户实测通过的SEAF运输机支援、复合弹道和飞矛距离修改经验。[常驻 Lua HUD](../skills/helldivers2-hellforge-stratagem/references/native-lua-hud.md)保留光学迷彩0.3.3历史绘制脚本，包含独立UI世界、3x5像素百分比和10Hz变化更新；2026-11-25用户已确认HUD显示正常。后续迷彩修正见下一节，联机与帧率开销仍未单独验证。资料和脚本不包含游戏资源或运行时内存导出，也不改变本仓库查询工具的只读行为。

## 复合兵装与BFV音频

新增[弹链背包与初始化复盘](../skills/helldivers2-hellforge-stratagem/references/composite-belt-weapons.md)，记录索引表已满、实际背包身份、异步资源与一次性初始化造成的连锁故障。2026-11-29用户确认战地支援0.4.10正常，联机与其他战备不据此扩大验收。

[BFV音频与F9设置](../skills/helldivers2-lua-mod/references/BFV_HELLFORGE_AUDIO.md)解释字段名为hex但内容实际为Base64导致音库注册失败，以及Chef语言和设置接口的私有适配。全部BF1/BF5/BF6素材通过原生解码、格式注册和上传检查；实际发声仍待用户确认，不上传音频素材或游戏档案。

## 独立模块与迷彩修正

新增[独立模块 Skill](../skills/helldivers2-hellforge-modules/SKILL.md)，保留空投拾取后安装、不占背包槽的原生事务与原创源码。2026-11-26用户确认迷彩模块能与其他背包共用，最终骨骼折射修正效果正常。2026-11-30补充外骨骼移速、减速减免、通用装填与短指令前缀检查；0.6.3仅编译和定向离线检查通过，未实战。没有把单人模块当成已完成的联机装备框架。

[角色折射记录](../skills/helldivers2-hellforge-stratagem/references/skinned-refraction.md)解释固定十字姿态、错误的静态折射着色器、材质槽userdata和背包恢复问题；[HP HUD+记录](../skills/helldivers2-lua-mod/references/HP_HUD_FIX.md)解释自动敌人分类及失败缓存。源码快照不含游戏资源、SDK、二进制成品或运行时内存导出。

## 开发与验证

`python -m unittest discover -s tests -v`。测试只生成合成结构，不上传或依赖游戏资源。C4 从错误组件到正确背包储量表的复盘见 [C4 案例](../skills/helldivers2-lua-mod/references/C4_CASE.md)，可复用的 MOD 开发规则见 [Skill](../skills/helldivers2-lua-mod/SKILL.md)。查到某个值不等于证实其作用：仍需同类记录对照、版本锁定和针对性游戏内验证。
