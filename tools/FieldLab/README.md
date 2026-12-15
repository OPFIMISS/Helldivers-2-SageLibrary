# FieldLab

将本目录复制到 HellForge 安装目录下的 `development/FieldLab`，与 `development/Helldivers-2-SageLibrary` 并列。测试夹具需要用户本机安装的对应 MOD 源码，仓库不包含游戏数据、模组本体、日志或测试输出。SageKit 的独立测试可直接运行 `python sagekit/manage.py check --install <HellForge目录>`。

双击 **FieldLab.cmd**，或在 HellForge 根目录运行下列命令。工具仅在本地运行，默认检查已安装的先进智能科技战备源码。不会启动游戏、修改游戏设置或部署编译结果。

| 命令 | 用途 |
| --- | --- |
| `python -X utf8 development/FieldLab/lab.py check` | 一次完成离线测试、隔离构建和最近一次会话分析 |
| `python -X utf8 development/FieldLab/lab.py check --only audio` | 只跑音频回归。也可选 sdk、native、rows、refusal、probe、state、fx、range、telemetry、hud、archive、shader、build |
| `python -X utf8 development/FieldLab/lab.py search hf_on_damage` | 查接口签名、头文件行号和源码匹配位置 |
| `python -X utf8 development/FieldLab/lab.py replay --session 会话目录名` | 分析指定会话。省略 --session 时取最新模组日志，也支持单个日志文件 |
| `python -X utf8 development/FieldLab/lab.py watch --open` | 每 3 秒检查会话变更，自动跟随新日志，按 Ctrl+C 停止 |

**结果**在 out 目录。report.html 显示离线结果、会话证据和可检索接口目录。session.html 是独立复盘，live.html 用于跟踪，查阅接口时暂停网页刷新。各自都有同名 JSON，sdk.json 保存完整索引。check 的退出码 0 仅表示所选离线检查通过，1 表示检查失败。加 --strict 后，会话失败、警告或缺证据也会返回 2。历史日志不会被当成本次构建的运行结果。

**依赖**为 Windows、Python 3.10 以上、提供 lupa.lua51 的 lupa、本机 tools/zig、app/sdk、HellForge CLI 和 Windows SDK x64 fxc.exe。编译只写入开发输出和工具缓存。--candidate 读取此次开发副本 work/src，资源仍取已安装 MOD，日常使用默认路径。

**覆盖范围**

- 接口目录从 SDK 头文件读取 HfApi、命名函数、全局对象、回调、组件与事件字段。源码引用由文本匹配得到，宏、别名、间接引用可能遗漏。新增依赖时对照 out/bindings.generated.h，更新模组 src/gameplay/field_lab_bindings.h 后重新构建。
- FieldLab v1 随模组加载，一次检查所列 API 指针和命名函数的可用性。它不调用这些游戏函数做探测。运行时按通道记录护甲结算前的事件样本、独立击杀事件和每种音频的首次提交。旧会话仍能分析输入、轨迹、超时、目录、坍缩和加载错误。
- runtime.c 编译当前模组，替换 SDK 服务与音频设备。scene.lua 执行实际 HUD，range.lua 执行实际训练场补丁中的目录扩展。checks.py 校验 Lua 打包一致性，并编译着色器核对 GPU 补丁指令。新增 C 场景时在 runtime.c 分派，在 checks.py 的 CASES 注册。
- 模拟设备提交成功不保证玩家听到声音。事件里的 amount 在护甲和倍率结算之前，无法证明最终生命值变化。模型遮挡、特效观感、真实物理碰撞及多人同步仍需游戏环境。工具不会推测 SDK 未公开的内部接口。

## 战斗与音效定向检查

双击 Combat.cmd，或从 HellForge 根目录运行 `python -X utf8 development/FieldLab/lab.py check --only combat`。加 `--mod development/Field153/stage` 可先测开发副本。也可选择 life、flame、ammo、audio 或 audit。战斗夹具从 FieldSupport 0.15.3 的源码编译。其他 MOD 可用 SageLibrary 的 `hf.py audit <目录名>` 做静态筛查。

- life 在真实设置函数里读取湮灭直击与探测、复合兵装六种弹丸的最终值，喂入零寿命、非数和方差达到 1 的反例。没有套用统一的任意寿命。运行时另查本模组已登记的弹丸 ID 并报告异常行。
- flame 用模拟 SDK 记录检查原版行未被改写，玩家射流弹丸为 0，私有伤害、三项作用力、继承状态及焚身爆炸载荷是否保留。原版载荷在夹具中由哨兵值模拟，真实火焰范围与持续时间需进游戏确认。
- ammo 扫描炎息 0 至 400 单位的燃料读数、每次 12 单位的消耗和拔包归零，检查撕裂者、两种散热读数及双曜弹匣确实经过空仓后才恢复。运行时对原版 HUD 查询分别采集库存与返回值。监测不到 UI 请求不代表左下角已显示。
- audio 使用实际 14 个加载槽位，检查 12 段黑洞音效向模拟设备提交的顺序和字节数。
- replay 识别弹丸寿命异常、射流参数、HUD 读数及早于当前 DLL 的历史会话。历史异常保留供排查。

## SageKit 前置库

双击 SageKit.cmd 可运行独立模拟检查和官方 CLI 示例编译，随后显示本机战备的 SDK 依赖。不会覆盖战斗报告。命令行与建库说明见 [SDK 精确查询](../../docs/hellforge-index.md) 与 [SageKit](../../sagekit/README.md)。接口目录的 probe_only 表示运行时探针仍检查该入口，扫描没有看到直接使用。普通同名字段不再计为 API 调用。

## 原生词条与炮塔定位

双击 NovaReview.cmd 或在已复制的 FieldLab 目录运行 `python -X utf8 nova_review.py`。需要已建立本机资源索引与 SDK 结构索引。脚本将当前 Lua 候选名与原版炮塔骨架对照，并从最近 16 份战备日志中分别统计军械库条目、战备编号、自定义标签引用、原生特性读取与模型节点命中。结果写到 out/nova-review.md 和同名 JSON。只统计已有记录，不能代替屏幕显示与任务内行为验证。

## 按现象选择测试

双击 Brief.cmd 输入一句描述，或执行 `python -X utf8 brief.py "奇点外圈吸不动" --run`。需要同级的 Helldivers-2-SageLibrary。详见 [从玩家描述定位源码](../../docs/player-workflow.md)。supply 只检查 B-400 的比例分支、归属和模块通知去重，gravity 检查奇点的外圈速度和重叠选择。两者均不能证实游戏内物品身份或实际物理效果。
