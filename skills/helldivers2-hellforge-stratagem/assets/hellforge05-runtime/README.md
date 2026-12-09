# HellForge 0.5 运行修复源码

`loader.patch` 基于 HellForge 806685d8 的加载器源码，遵循原项目许可证。应用前核对源码版本，不跨版本直接覆盖。

`hf05_layout.h` 和 `range-layout.lua` 是本轮动态布局读取的辅助实现。使用位置、容量约束和验证边界见 [运行修复记录](../../references/hellforge05-runtime-repairs.md)。

这里仅提供源码补丁与辅助代码，不含游戏资源、编译后的加载器或用户日志。补丁已在对应版本离线构建并完成定向检查，尚未进行游戏内或多人验收。
