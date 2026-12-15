# HellForge 本机开发索引

在 SageLibrary 根目录执行 `python hf.py status` 查看版本、索引时间、数据来源和解析警告。AI 可以直接调用 MCP 的 `hellforge_lookup`。所有查询返回 JSON，资源 ID 用十六进制字符串表示。

[战斗机制、原版候选与离线测试](combat-workflow.md)支持按中文术语找字段和对照数据。

按日常描述查过去反复遇到的问题和定向测试，见 [需求与验收](player-workflow.md)。

## SDK 精确查询与依赖

优先用 `sdk` 查当前头文件，`needs` 反查已安装 MOD 的接口依赖。结果可直接传给 AI。前置库的接口和示例见 [SageKit](../sagekit/README.md)。

~~~powershell
python hf.py sdk
python hf.py sdk 加载资源包 --limit 1
python hf.py sdk HfApi.subscribe
python hf.py sdk hf_on_damage --kind event
python hf.py sdk HfSprayWeapon
python hf.py sdk HfProjectileSettings.lifetime
python hf.py sdk --kind kit --limit 20
python hf.py needs Field-Support-0.12 --kind api
python hf.py needs Field-Support-0.12 --file cutter.h
~~~

MCP 通过 `hellforge_lookup(action="sdk", q="游戏线程", limit=1)` 和 `hellforge_lookup(action="needs", q="Field-Support-0.12", kind="api")` 读取。空查询显示类别统计。支持 kind、file、limit 和 offset。命中结构体返回成员名，查询完整字段名能得到偏移、字节数与 SDK 注释。区分大小写完全相同的首选结果，例如 `HF_ON_DAMAGE` 是事件常量，`hf_on_damage` 是订阅函数。similar_only 只提示候选。示例按源码名称匹配，不能证明同名变量的具体类型。api_reference_only 包含地址判断等未见直接调用的入口。代码生成、间接调用和条件编译仍需结合构建核对。

索引使用 Clang 按 Windows x64 ABI 解析本机 11 份 hellforge_*.h 与 SageKit，略过未知填充字节和库内私有函数。结构体大小包含填充字节。仅构建时依赖 libclang 与安装目录中的 Zig 头文件。首次在仓库根目录运行以下命令。

~~~powershell
python -m pip install --target .sagelib/clang-python libclang==18.1.1
python hf.py sdk-build
~~~

框架、头文件或 SageKit 更新后运行 `sdk-build`。编译器报告解析错误时保留原有数据库，过期索引拒绝查询。源码示例使用原来的本机快照，改动 MOD 后执行 `refresh`。这两个命令不会重新解包游戏资源。

## 从任务定位实现

| 想知道什么 | 命令 |
| --- | --- |
| SDK 如何声明，哪些 MOD 用过 | `python hf.py find add_beam` |
| 原生函数的 C 签名 | `python hf.py symbol BeamWeaponRecord --kind native` |
| 组件字段、类型、偏移和原注释 | `python hf.py symbol HfBeamSettings.damage` |
| 切割者在哪调用接口 | `python hf.py refs add_beam --file cutter.h` |
| 读引用附近的实际代码 | `python hf.py read --file app/sdk/hellforge_mod.h --line 1644 --limit 6` |
| 通过编号找 unit | `python hf.py asset LAS-98 --kind unit` |
| 查模型的枪口、父骨和局部位置 | `python hf.py bone 枪口 --unit LAS-98` |
| 展开完整骨架，包括未命名节点 | `python hf.py bone --unit d54b9505c0f72873 --limit 50` |
| 由节点哈希反查模型 | `python hf.py bone 57520abf` |
| 查资源引用和反向引用 | `python hf.py links 1ebe3ca801a89646` 和 `python hf.py used-by 228f6c8f03df56df` |
| 只看指定 ZIP 选项 | `python hf.py links 1ebe3ca801a89646 --file CannonSentry` |
| 查一个档案或同名覆盖 | `python hf.py asset cf1acde501ccfa1b` |

`find` 合并符号、用法、资源和骨骼。用 `find "LAS-98 枪口"` 可直接取枪口候选。结果中的 `next` 是下一页的 `--offset`。每页至多 50 条。代码里的 `line` 从 1 开始，骨骼 `idx` 为原始零基索引，不可直接当作 Lua 节点句柄。骨骼名称来源分为 bones、dictionary 和 unknown。坐标为局部静止姿态。

MCP 参数与命令同名，示例如下。

```json
{"action":"bone","unit":"LAS-98","q":"枪口","limit":4}
```

使用 `status` 确认目标构建。查看 `symbol`、`refs` 和 `read` 后再采用案例。SDK 有声明不代表目标构建已加载该实现。符号提取按源代码语法模式匹配，跨行宏、函数指针和动态生成的 Lua 名字可能漏检。此时用 `refs` 查原文词，或用 `search_api` 直接查当前 SDK。历史经验和旧字段继续用 `search_code`、`diagnose` 和 `search_fields`。

## 建库与刷新

需要 Python 3.10+、SQLite FTS5。本机完整资源读取使用 .NET 10 SDK 和安装目录的 HellForge.Core.dll。项目位于 HellForge 的 development 文件夹时可自动定位。其他位置设置 `SAGELIB_HELLFORGE_ROOT`。可选的 `SAGELIB_HASHES` 指向含 hashes.txt、thinhashes.txt 等文件的词典目录。没有词典时保留资源 ID。

```powershell
python hf.py build
python hf.py refresh
python hf.py build --hashes D:\hashes --zip "D:\mods\Example.zip"
```

首次完整建库及游戏、资源包或框架变化后使用 `build`。每个外部参考 ZIP 都需单列一个 `--zip`，重建不会自动保留上次的 ZIP。只改源码时用 `refresh`，保留资源与 ZIP 索引。缺少游戏数据时 `build --code-only` 可建立仅含源码的索引，此操作会替换原快照。数据库位于 `.sagelib/hellforge.sqlite3`，构建完成后才替换。MCP 只开放查询，无权建库或指定未索引文件。

完整索引覆盖本机 SDK 和 mods 目录中支持的源码与文档、游戏档案、已安装补丁和指定 ZIP 的主资源表。ZIP 不解压到游戏目录。资源按来源保留多个版本，出现于 mods 不代表启用，出现于某个 ZIP 选项不代表已选中。读取器从 unit 解析骨骼、状态机和材质，从材质识别父材质。粒子及其他四字节对齐位置的 ID 命中标为 `candidate`，需要结合格式或原版对照判断。未解析的游戏函数、加密名称、运行时对象及所有渲染效果均不在保证范围内。

## 切割者案例

原版 LAS-98 的实体 ID 为 `d54b9505c0f72873`，枪口节点 `attach_muzzle` 的索引是 17，父节点 10 对应 `boss`。Flowing Colorful Laser 0.4 的 CannonSentry 选项在粒子 `1ebe3ca801a89646` 的 +0x458 和 +0xC64 替换两项材质。可分别用 `--file game` 和 `--file CannonSentry` 对照，再查新材质的 `links`。共享的父材质包含像素着色器，沿光束的插值与游戏时间决定色相。查 `links af7fb50082e92437 --file patch_20` 可以核对切割者测试包的独立粒子，前提是该包已索引。

后续可按需求将查询结果接到已有 HD2 资源迁移助手，复用 JSON 输出。当前两个项目无运行依赖。
