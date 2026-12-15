# SageKit 0.1.0

面向 HellForge 0.5、SDK20 的 C 前置库。每个 MOD 将 include/sagekit.h 编进自己的 DLL。玩家不需要安装公共 DLL。每个上下文只属于一个 MOD，各个 MOD 之间不共享计时器、指针和库存。包内没有游戏资源和 SDK。当前在游戏构建 25480438 对应的本机 SDK 上完成了模拟检查和示例构建，尚未进入游戏验证。

## 建立项目

在此目录执行下列命令。new 只创建新目录，遇到已有目录会退出。示例会在实体数据就绪时写日志，进入任务两秒后再写一次。也可把 include/sagekit.h 复制到现有项目 src，按 example/src/main.c 合并现有初始化入口。example 是生成器的模板，new 会自动放入头文件。

~~~powershell
python manage.py new studio.first-mod D:\HellForge\HellForge\development\FirstMod --title "第一个模块"
D:\HellForge\HellForge\app\cli\HellForge.Cli.exe build-mod --mod D:\HellForge\HellForge\development\FirstMod
python manage.py check --install D:\HellForge\HellForge
~~~

检查使用本机 tools/zig 和 HellForge.Cli，在临时目录执行模拟测试并编译示例，结束后清理临时输出。SDK 查询独立运行，仓库内可执行 python hf.py sdk --kind kit --limit 20。

## 使用约定

| 入口 | 约定 |
| --- | --- |
| SK_HAS、sk_init | 按 API 表长和非空指针检查，使用零初始化、会话期有效的 SkContext。初始化和注册辅助函数均以 1 表示成功，MOD 自己的 init 仍以 0 成功 |
| sk_on_load | 转换 SDK on 返回值。可能在注册时回调，加载线程和游戏线程的数据需要隔离。此回调直接交给加载器，sk_stop 不会撤回它 |
| sk_listen、sk_start | 在初始化时先登记监听，再启动一次。每种事件订阅一次，按本 MOD 内优先级从高到低分发，同级保持登记顺序。传入具体事件结构的 sizeof，回调结束后不得保留事件指针 |
| sk_after、sk_cancel、sk_cancel_owner | 游戏线程使用。任务内按秒调度，0 延迟排到下一次更新。每项功能使用独立的非零 owner。返回 0 表示队列已满或请求无效。同帧到期的任务按槽位执行 |
| sk_package | 游戏线程请求资源，同一帧合并查询。-1 本地拒绝、0 加载器拒绝或失败、1 加载中、2 驻留。加载期间需再次查询，成功和失败均在本上下文缓存到会话结束 |
| sk_stop | 停止游戏事件分发并清空延迟任务。上下文继续保留给加载器，不能释放或重新初始化 |
| sk_lifetime | 检查继承完成后的弹丸寿命和浮动，返回最短寿命。没有给定弹丸的喷射器不走此检查 |
| sk_ammo | 从同一次库存读取生成余量、容量、完整可用次数及余数。交给原版 HUD 和自制 HUD 的适配器使用，不修改库存、不自动接管 UI |

每个上下文最多登记 32 个监听、64 个待执行任务和 32 个资源包，仍受加载器自身限制。生命周期只自动处理任务进出。玩家死亡、卸下装备时由调用方取消对应 owner，在释放回调数据前完成清理。库不接管多人同步、原版资源注册、共享组件写入或游戏线程之外的工作。SDK 的事件订阅部分失败时，已注册的分发回调保持静默，加载回调仍归 SDK 管理。

## 后续集成顺序

1. 先在开发副本让实际 MOD 的原版 HUD 与自制 HUD 共用同一份库存快照，保留各自显示格式。用 FieldLab 的燃料与换包场景复核。
2. 逐个迁移长时效果和音效的调度。资源驻留成功后才提交效果，任务退出或实体失效后取消，逐项检查重复触发与提前中断。
3. 等存在两个独立 MOD 需要共享同一份状态时，明确数据所有权、版本、加载顺序、退出清理和联机权限，再决定是否引入公共运行时。当前库没有跨 MOD 服务发现和热卸载协议。
