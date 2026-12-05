# 定向护盾模块：零次数的完整拒绝链

环境为 HellForge 0.4 / SDK16 / 游戏 25480438，MOD 0.8.24。2026-12-05 用户确认上轮修复仍失败；本轮加载器修正已编译和部署，仅通过定向离线检查，没有新的游戏内通过记录。

## 已定位故障

| 阶段 | 证据与处理 |
| --- | --- |
| 原生接口 | 上轮签名漏掉 REX 前缀 `40`，导致 `Defense module: native signatures refused`。按已采集构建的真实字节修正，不能从反汇编文字重拼或删除校验。 |
| 实体注册 | 修正签名后仍报告 `component 194 of the base is not understood (slots 0); not registered`。日志已证明原生 hook 成功，继续改签名无效。 |
| 组件复制 | `.own_all=0` 只避免不必要的私有记录复制。新实体仍需在每个共享组件表里登记索引，不能绕过 `ComponentsUnderstood`。此前认为它足够修复，是错误判断。 |
| 数据应用 | 注册被拒绝后出现 `the entity has no record of its own`，随后 `Directional shield data: REFUSED; call disabled`。使用次数 0 是后果，不应强制改为无限次。 |

## 两槽识别修正

组件目录记录组件 194 为两槽、一个四字节记录。已有镜像的 `0x5044A6` 和 `0x50452B` 读取该表，`0x50449F` / `0x504521` 对索引按位与 1，`0x5044DB` / `0x504569` 限制两次探测。0.4 加载器的 `kSlots` 漏掉它，故 `SlotsOf(194)` 返回 0。

当前补丁只补 `{194, 2}`，不改变游戏查找函数，也不扩大该表。共享表还有一个空槽时可登记模块屏障；其他 MOD 也占用这个空槽时仍会安全拒绝，不能承诺无限增加同类实体。后续真要扩容，必须同时核对全部内联查找，而非只增加分配大小。

屏障只有 Shield 与 Health 拥有私有记录，其他组件共享 SH-51 基底。实体就绪时校验装甲 4、能量 2000、主生命及正面生命各 900；接口、实体和数据均就绪后才允许使用。原版屏障数据不改。空投安装、跟随朝向、近战及爆炸拦截仍需实机验证。

定向检查执行了真实加载器的注册前置判定与共享索引写入，验证原生两槽查找字节、原始记录保持不变，以及第三个索引拒绝。只核对 `.own_all=0` 或“代码能编译”的检查不足以发现此次问题。

最小补丁见相邻战备 Skill 的 `assets/hellforge04-capacity/shield-component194.patch`。本机完整实现位于安装目录 `mods/Field-Support-0.8/src/gameplay/defense_modules.h`，加载器源及检查在 `development/HellForge04-Capacity`；本资料库不携带游戏镜像或运行 DLL。
