# 代码与故障检索

`code_library.py` 用 Python 标准库和 SQLite FTS5 检索本仓库，不需要联网、代理或游戏运行。首次查询建立 `.sagelib/code.sqlite3`；之后仅根据文件时间和大小判断是否更新，不扫描游戏、不计算资源哈希。缓存不上传 Git。

## 使用

```powershell
python code_library.py search "MDL迁移" --framework 0.4 --runtime bridge
python code_library.py search "专属背包" --framework 0.4
python code_library.py diagnose "component 194 of the base is not understood (slots 0); not registered"
python code_library.py get skills/helldivers2-lua-mod/assets/mdl-hellforge/pixel_adapter.lua --anchor "function H.step"
```

中文按相邻两字检索，也支持英文符号、错误信息和主题别名。查询结果含路径、当前行号、标题锚点、相关实现及验证说明。`get` 返回锚点前后有限行数，不声称自动解析完整 C/C++ 函数；较长实现可用另一个函数名继续取片段。

| 过滤项 | 用法与含义 |
| --- | --- |
| `--framework 0.4` / `0.5` | 先排除不适用环境，再排列相关结果。0.5 目前只有迁移评估，不是已兼容实现。 |
| `--runtime native` / `BSL` / `bridge` / `assets` | 分别对应原生、游戏 Lua、私有桥、资源工具。 |
| `--status user-verified` | 该主题注明的历史功能得到用户确认，不外推到新增改动。 |
| `--status offline-checked` | 只完成编译或定向离线检查。 |
| `--status mixed-evidence` | 历史成功与后续未实测改动共存，必须阅读具体说明。 |
| `--status migration-plan` | 迁移方案，尚未执行。 |

## MCP

现有 `mcp_server.py` 保留 `search_fields`，新增 `search_code`、`get_code`、`diagnose`。MCP 仍按原字段查询文档配置；新增检索不需要旧字段数据库。没有配置 MCP 时直接用上述命令即可，工具不会自行注册到聊天客户端。

`diagnose` 输出候选原因和下一步检查，不自动改游戏，也不把相似错误当作同一次故障的证据。原始日志不进入索引；只收录经过整理的公开故障特征。

## 维护

详细文章和代码仍放各 Skill 的 `references/`、`assets/`、`scripts/`。`docs/code-catalog.json` 只登记稳定主题 ID、别名、来源路径、环境和验证状态，不抄一份实现。新增主题登记一次；修复已有主题更新原文和状态即可，不追加首页流水账。

入口先读环境与状态，再取相关代码，最后核对依赖。无主题标注的文件可全文命中，但过滤环境时不会假定其兼容；行号由当前文件生成，不手工维护。
