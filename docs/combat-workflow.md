# 战斗机制与原版实现查询

先用 `python hf.py combat 火焰射流` 或 `hellforge_lookup(action="combat",q="火焰射流")` 找到原版候选和字段。用 `asset` 查所属档案，用 `links` 查资源引用，再读 `symbol`、`refs` 和 `read` 给出的原始声明与调用。没有对应 Wiki 资料时保留未知，仍可在本机 SDK 内容宏中按名称、编号查找。

## 术语与检查点

| 设计用语 | 读取位置 | 检查点 |
| --- | --- | --- |
| 推力、击退力 | HfDamageInfo.push_force | 命中层的推动强度。直接设置速度可能绕开抗性或动画 |
| 踉跄 | HfDamageInfo.stagger | 看目标反应，单独排除击退、眩晕和恐慌 |
| 拆毁 | HfDamageInfo.demolition | 看目标阈值、接触位置、伤害种类。不能从穿甲或生命伤害推算 |
| 弹丸寿命 | HfProjectileSettings.lifetime 和 lifetime_variance | 单位为秒。检查最后写入的有效值和最短寿命。未设置时先确认继承值 |
| 玩家火焰射流 | HfSprayWeapon.damage | 25480438 玩家喷射基底保留 projectile 为 0，射流直击与点燃后的持续伤害分层 |
| 烈焰弹的地面火场 | HfProjectileSettings.impact_explosion | 查撞击爆炸、火场载荷、资源包驻留、敌人后续进入时是否受伤。不能用火焰粒子作为证明 |
| 左下角原版 HUD | 实际弹匣或背包余量、最大容量、每发消耗 | 在自制 HUD 关闭后检查射击、空仓、取消、换包、补给和装填。界面查询不得写入库存 |

[AR-23P 中文数据](https://helldivers.wiki.gg/zh/wiki/AR-23P_Liberator_Penetrator)与[英文数据](https://helldivers.wiki.gg/wiki/Lib_Pen)将拆毁、踉跄、击退分别列出，三者在此例中恰好都是 10。[拆毁强度](https://helldivers.wiki.gg/zh/wiki/拆毁力?variant=zh-cn)还列出了生成点的特殊条件。

[G-8 焚身](https://helldivers.wiki.gg/wiki/Immolation)的落点燃烧区约持续 27 秒，目标身上的燃烧状态为 3 秒，爆炸踉跄 40、拆毁 0。不能把这组数值当成自定义爆炸的实测结果。[B/FLAM-80](https://helldivers.wiki.gg/wiki/B%2FFLAM-80_Cremator)和 [FLAM-40](https://helldivers.wiki.gg/wiki/FLAM-40_Flamethrower)的射流、恐慌、减速和后续燃烧分开记录。数据文件为 [combat-data.json](combat-data.json)，收录四份与当前任务直接相关的 Wiki 对照表，其他装备按本机 SDK 搜索。页面版本和本机游戏构建分别标注，数值不会自动写回游戏。

## 从检索到验证

用 `compare` 按条件反查原版实现。已从 [Wiki 伤害对照表](https://helldivers.wiki.gg/wiki/Damage_Comparison) 整理 283 条有数值的攻击记录，覆盖六种攻击类型。这是可检索的部分数据，缺失行及空白数值未补零。归属不明确的续行仅保留攻击简码。简码与译名用于检索，游戏 ID 另查本机 SDK。装备页与总表分开返回，例如 FLAM-40 的射流推力在总表里为 5。

~~~powershell
python hf.py compare "火焰 推力>=5 踉跄>=5 拆毁>=10" --kind spray --limit 20
python hf.py compare "推力>=30 拆毁>=30" --kind explosion
python hf.py compare AR-23P
python hf.py compare 焚身
~~~

MCP 使用 `hellforge_lookup(action="compare", q="火焰 推力>=5", kind="spray")`。多个条件同时生效，支持标准伤害、耐久伤害、DPS、推力、踉跄和拆毁。用 next 作为下一页 offset。状态标识描述攻击附带的效果，不能证明落点有持续火场。

在 SageLibrary 根目录运行下列命令。

```powershell
python hf.py combat 推力
python hf.py combat 子弹寿命
python hf.py combat 焚身
python hf.py combat 原版HUD
python hf.py audit Field-Support-0.12
python hf.py report
```

`audit` 只读已安装 MOD 源文件，列出弹丸注册位置、显式非法寿命和可疑射流写入。间接赋值、复杂宏及原版继承仍需编译夹具或实机最终行核对。MCP 可查 `combat`、`audit` 与 `report`，不会执行被查 MOD。FieldLab 独立工作，未安装时仍能查本机 SDK 与原版资料。

在 HellForge 根目录执行 `python -X utf8 development/FieldLab/lab.py check --only combat`。先查看离线结果，再看会话时间。若 `historical_session` 为 true，日志早于当前 DLL。测试工具没有读到的证据不得推断为通过。
