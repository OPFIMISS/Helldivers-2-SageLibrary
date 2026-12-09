# Helldivers 2 SageLibrary

[English](README_EN.md) · [Skill 索引](skills/README.md) · [离线字段查询](docs/field-query.md)

面向 HellForge MOD 开发的代码与经验资料库，按任务查找实现、踩坑记录和可复用源码。主要案例基于 HellForge 0.4 / SDK16；战备包自身的 0.8 等版本号不代表框架版本。

## 从这里开始

| 要做的事 | 入口 |
| --- | --- |
| 按问题找代码、案例或迁移记录 | [Skill 分类索引](skills/README.md) |
| 按症状检索、过滤环境、读取代码片段 | [CLI 与 MCP 代码查询](docs/code-search.md) |
| 查询本机 SDK 接口、版本和内容编号 | [本机接口查询](docs/code-search.md#直接找本机接口) |
| 迁移官服素材、规划切变武器适配 | [资源迁移助手方案](docs/resource-migration-assistant-plan.md) |
| 新增战备、武器、锁定、镜头和 HUD | [战略配备 Skill](skills/helldivers2-hellforge-stratagem/SKILL.md) |
| 不占背包槽的迷彩、外骨骼等模块 | [装备模块 Skill](skills/helldivers2-hellforge-modules/SKILL.md) |
| BSL Lua、MDL 迁移和 HUD 兼容 | [Lua MOD Skill](skills/helldivers2-lua-mod/SKILL.md) |
| 模型、骨架与资源补丁 | [资源制作 Skill](skills/helldivers2-hellforge04-assets/SKILL.md) |
| 查询已有解码数据的字段和资源 ID | [查询工具用法](docs/field-query.md) |

## 使用边界

查找资料可直接从索引进入对应文档，也可用 `python code_library.py search "MDL迁移"` 检索。MCP提供代码查询、片段读取和故障候选；原有 `search_fields` 与 `sagelib.py` 保留，查询用户已有的解码数据，不与HellForge运行接口互相替代。

案例中的游戏构建、接口、验证状态以各文档为准。仓库不附带游戏原版资源、内存转储或完整商业模型。

## 维护方式

首页只保留导航，不追加每次修复的流水账。经验写进所属 Skill 的专题文档，原创代码放在相应 `assets/` 或 `scripts/`；新增主题时更新分类索引，已有主题只更新原文。提交历史用于追踪每次变更。
