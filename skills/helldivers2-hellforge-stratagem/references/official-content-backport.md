# 官服内容回迁 HellForge

研究日期 2026-12-09。本轮未下载、转移游戏资源，也未修改游戏本体。

## 已核实

Steam 官方公告《Wings of Annihilation: 8.0.0》于 2026-12-08 发布。可从 Valve 官方接口复核：

`https://api.steampowered.com/ISteamNews/GetNewsForApp/v2/?appid=553850&count=10&maxlength=0&feeds=steam_community_announcements`

公告文章标识为 `1851095567590636`。内容包括 Cyborg Hound、Siege Cruiser、Autonomous Strafer、Fleet Carrier、新任务、城市更新与 Combat Belt。新内容不只是武器资源。

本机仍是游戏构建 25480438。已审阅的 HellForge 0.5 同样针对该构建；框架升级不会自动带来官服 8.0.0。

本机已有 `mods/scope-of-authority` 的“权威之镜债券（无缝联机）”移植包，不能据此认定已经具备整期官服版本。用户提到的毒瘴变种尚未逐实体核对是否有预留资源。

## 最快的路线

| 内容 | 推荐做法 | 难度判断 |
| --- | --- | --- |
| 武器模型、贴图、声音、图标 | 从本人合法持有的 Steam 游戏按资源 ID 读取，检查完整依赖，复制到私有名称，绑定旧版已有武器逻辑。 | 最适合先做小规模试点。 |
| 相近原型的新武器 | 借用旧武器骨架、动画、组件与射击路径，迁移外形与数值，补必要行为。 | 有机会较快实现，但不是自动移植。 |
| 毒瘴敌人变种 | 先查旧库有无模型/骨骼/行为预留；如有，基于原兵种注册独立变体并添加毒气行为、抗性与生成入口。 | 外观复刻通常比完整原版 AI 迁移更可控。 |
| 8.0.0 战斗腰带 | 用旧版库存、HUD 与原生动作做同类功能；新槽位、双手物品交互和联机需自行实现。 | 不能只搬 UI 文件。 |
| 新敌人、新飞行载具 | 检查实体组件、行为树节点、动画事件、碰撞、伤害与网络字段；缺少新版处理器时做旧版替代实现。 | 整套原样回迁通常不快。 |
| 舰队任务、城市与终端小游戏 | 涉及地图生成、导航、目标脚本、后端任务及新交互代码。 | 不适合作为第一批快速移植。 |
| 新版 game.dll / EXE / 联机协议 | 需要框架上游支持完整新构建；不在旧环境直接替换。 | 独立框架适配工程。 |

## 0.5 已有可利用的工具

当前安装 `app/sdk/docs/modding/data.md` 与应用源码 `806685d8` 支持资源声明 `"source": "steam"`，从玩家本机 Steam 安装读取新版资源。`copy` 可用自有名称避免覆盖旧资源；`include` 的 Steam 资源必须在旧副本中不存在。过去版本也支持 `"source": {"build": "日期或 depot:manifest"}`。早期 `a4898611` 评估保留作历史依据，实际接口以当前安装为准。

材料转换会按旧副本的着色器布局重建，但这不保证新材质语义、模型版本、组件或动画逻辑都兼容。先用一个独立武器完成最小移植，再扩大到一组装备。

分享优先用资源声明/配方，让每位玩家从自己持有的游戏重建，不把官方整套资源提交 Git。当前已安装0.5；`assets-rebuild --mod <目录> --steam yes` 已实际用于光学包。其他命令仍须核对当前CLI帮助，不能把0.5命令照抄到0.4。

相关本地源码依据：

- `app/sdk/docs/modding/data.md` 的 source: steam / source: a past build。
- `temp/hellforge05-source/HellForge-806685d8/docs/modding/assets.md` 的资源配方、依赖与局限。
- `temp/hellforge05-source/HellForge-806685d8/src/HellForge.Core/GameData/BuildResources.cs`。

完整工具设计见 [资源迁移助手方案](../../../docs/resource-migration-assistant-plan.md)，具体步骤见 [切变案例](../../../docs/shear-migration-walkthrough.md)。目标SDK已出现LAS-22 Shear候选，优先核对旧版预留完整性；宏存在不等于完成迁移。

## 实施建议

先拿一把新武器或一种毒瘴变种试点，输出资源依赖表、缺失组件表和旧版替代方案。完整资源列表必须以实际官服文件为准，本轮没有把公告名称当作有效资源 ID。

反作弊与内容回迁是两个问题。资源读取不需要移植 EAC，也不需要绕过官服校验；不建议为了搬装备替换可执行文件或联网认证组件。
