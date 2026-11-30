# 复合兵装实现片段

2026-11-30，HellForge0.4/SDK16，Field Support0.7。这里只收录本项目编写的源码片段和图标绘制脚本，不包含游戏资源、SDK、DLL、音频或内存快照。

`composite_new.h`展示原生实体/背包/载荷注册；`composite_storm.h`展示真实电弧命中预算和逐枪去重辅助函数。两者依赖主包的类型、函数及状态，不能当作独立MOD直接编译。撕裂者辅助函数需要在`0x6128B0`原生发射入口调用`composite_ripper_begin`，再在`0x615940`每颗弹丸回调中传入真实`pellet_count`；不能单独套用去重函数或继续使用会重置的`+0x3C`计数。`feedback_source.h`是可选BFV来源通知桥；对应目录见相邻Lua Skill的`assets/bfv-custom-sources/custom_sources.json`。

`draw-icons.ps1`保存原创图标的代码绘制方式。资源封包仍需本机合法游戏数据和对应HellForge工具。行为边界与验证状态见`references/composite-06-arcs-and-flak.md`，框架补丁另见容量参考。

`composite_arc_targets.h`为0.7私有雷暴的存活敌人缓存及三处原生候选桥；其安装、settings和回流调用仍依赖主包。验证状态见参考中的0.7补充，不把编译通过记成游戏实测。
