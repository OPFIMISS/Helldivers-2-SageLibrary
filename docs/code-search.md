# 代码与故障检索

查本机 SDK、已安装 MOD 源码、骨骼和资源引用，使用 [HellForge 本机索引](hellforge-index.md) 或 MCP 的 `hellforge_lookup`。

HellForge 0.5出现“战备能注册，但轮盘、跳包、背包识别和像素HUD同时失效”时，先读[运行布局迁移](hellforge05-runtime-layout.md)，区分玩家/实体读取失败与Lua绘图失败。该页同时记录组件252与护盾194的真实限制。

`code_library.py` 用 Python 标准库和 SQLite FTS5 检索本仓库，不需要联网、代理或游戏运行。首次查询建立 `.sagelib/code.sqlite3`；之后仅根据文件时间和大小判断是否更新，不扫描游戏、不计算资源哈希。缓存不上传 Git。

## 使用

只找源码时加 `--sources`，排除说明文章和 JSON。直接按任务取资料用 `packet`，它先取源码并附关联原文件；不要求资源迁移助手存在，也不要求安装游戏。

```powershell
python code_library.py search "原生跳包" --sources
python code_library.py packet "原生跳包" --out <新的输出目录>
python code_library.py packet "切变 HF_ITEM_LAS22_SHEAR add_weapon" --install D:\HellForge\HellForge --out <新的输出目录>
```

任务包包含 `TASK.md`、`task.json` 和 `sources/`，保留原文件、命中片段的行号范围以及适用框架/SDK；不额外添加成功或研究阶段标签。`--install` 是可选项，只在需要查本机 SDK 时传入。导出前重新读取正文，文件变动后要求重查；不覆盖已有输出目录，不复制游戏素材。没有查到的实现不会自动生成。

```powershell
python code_library.py search "MDL迁移" --framework 0.4 --runtime bridge
python code_library.py search "专属背包" --framework 0.4
python code_library.py search "SDK20" --framework 0.5 --sdk 20 --game-build 25480438
python code_library.py diagnose "component 194 of the base is not understood (slots 0); not registered"
python code_library.py get skills/helldivers2-lua-mod/assets/mdl-hellforge/pixel_adapter.lua --anchor "function H.step"
```

中文按相邻两字检索，也支持英文符号、错误信息和主题别名。查询结果含路径、当前行号、标题锚点、相关实现及验证说明。片段围绕真正命中的行截取，`match_line` 与 `excerpt_start_line` 分别标明命中和片段起点，整句命中与关键词覆盖更多的片段优先。主题别名也可能命中，正文没有整句时不要当作该函数的定义。`get` 返回锚点前后有限行数，不声称自动解析完整 C/C++ 函数；较长实现可用另一个函数名继续取片段。

| 过滤项 | 用法与含义 |
| --- | --- |
| `--framework 0.4` / `0.5` | 按主题登记环境过滤；0.5 同时存在方案与离线迁移记录，具体看状态，不能把旧版成功外推。 |
| `--sdk 20 --game-build 25480438` | 同时核对 SDK 和游戏构建；未登记对应环境的主题不会混进来。 |
| `--runtime native` / `BSL` / `bridge` / `assets` / `tools` | 分别对应原生、游戏 Lua、私有桥、资源和本库工具。 |
| `--status user-verified` | 该主题注明的历史功能得到用户确认，不外推到新增改动。 |
| `--status offline-checked` | 只完成编译或定向离线检查。 |
| `--status mixed-evidence` | 历史成功与后续未实测改动共存，必须阅读具体说明。 |
| `--status migration-plan` | 迁移方案，尚未执行。 |
| `--status offline-migrated-runtime-pending` | 已完成注明的离线迁移，游戏和联机表现仍待确认。 |
| `--status user-confirmed` | 某专题采用的历史用户确认标签；与 `user-verified` 都是精确标签，不自动改名或合并证据。 |

## 直接找本机接口

仓库案例回答“怎么做过”，已安装 SDK 回答“这次有哪些声明”。两者分别查询，避免拿 SDK16 的历史代码去猜 SDK20 的字段。

```powershell
$env:SAGELIB_HELLFORGE_ROOT = 'D:\HellForge\HellForge'
python code_library.py environment
python code_library.py api HF_ENTITY_LAS22_SHEAR
python code_library.py api add_weapon
python code_library.py api add_explosion
python code_library.py api 'source: steam' --docs
```

也可以每次传 `--install <安装目录>`。`environment` 分别返回应用版本与提交、引擎版本与提交、游戏构建、SDK版本和 CLI 是否存在，不把两个提交混成一个。缺失的元数据返回空值，不猜版本。`api` 在 `app/sdk/hellforge_*.h` 检索，`--docs` 额外搜索其 `docs/`；所有查询词须出现在同一行，精确符号优先。未命中时缩短到实际符号，例如用 `add_weapon`，不要假定接口叫 `register_weapon`。

每次只返回有限声明及前后说明。进程内缓存按文件时间和大小失效，不读 EXE、账号、令牌、游戏内存或资源档案，不自动下载 SDK。本机路径来自参数或环境变量；MCP 只用环境变量指定的安装，不接受任意文件读取参数。返回的是声明证据，不能证明组件运行时就绪、资产完整或多人已同步。

推荐顺序：`environment` 确认环境 → `api` 找当前声明 → `search` 找同环境案例 → `get` 读取调用与失败处理 → 必要时查本机 SDK 文档及对应源码。零结果保留为未知，不自动套用最近似的历史偏移。

## MCP

现有 `mcp_server.py` 提供 `search_fields`、`search_code`、`get_code`、`diagnose`、`get_environment`、`search_api` 和 `collect_task_sources`。`search_code` 可传 `sources_only=true`；`collect_task_sources` 一次返回任务相关源码、行号和关联文件，不写任务包。SDK 查询需在 MCP 服务配置的 `env` 中设置 `SAGELIB_HELLFORGE_ROOT`；未配置时任务资料收集仍可读取仓库源码。它和旧字段工具的 `SAGELIB_GAME_ROOT` 含义不同。代码和接口检索不需要旧字段数据库或资源迁移助手。

`diagnose` 输出候选原因和下一步检查，不自动改游戏，也不把相似错误当作同一次故障的证据。原始日志不进入索引；只收录经过整理的公开故障特征。

## 维护

详细文章和代码仍放各 Skill 的 `references/`、`assets/`、`scripts/`。检索工具 `code_library.py`、`sdk_library.py`、`mcp_server.py`、`task_packet.py` 及 `tools/` 下的源码进入索引，并可用 `get` 读取；排除 bin、obj、缓存和生成目录。其他根目录文件不会因此开放。主题路径可以指向源码目录，其下文本继承该主题的检索别名。`docs/code-catalog.json` 登记稳定主题和来源，不抄一份实现；历史记录继续保留，不要求每次给新源码追加状态标签。

入口先读环境与状态，再取相关代码，最后核对依赖。无主题标注的文件可全文命中，但过滤环境时不会假定其兼容；行号由当前文件生成，不手工维护。
