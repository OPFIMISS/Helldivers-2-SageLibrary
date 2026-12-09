# 仓库维护

- `README.md` 和 `README_EN.md` 只保留简短定位与稳定导航，不逐次追加修复、日期或新版本流水账。
- 先查 `skills/README.md`，已有主题更新对应专题与源码；新增主题时才在索引加入口。
- 找实现先用 `python code_library.py search "关键词" --framework 0.4`，按故障用 `diagnose`，再用 `get <路径> --anchor <符号>` 读取有限片段；查旧解码字段才用 `sagelib.py`。无须通读整套Skill。
- 先用 `environment` 识别实际框架、引擎、游戏构建与SDK；框架过滤参数跟随目标，不固定为0.4。当前接口用 `api <符号>` 查询本机SDK（`SAGELIB_HELLFORGE_ROOT`），不要凭旧例子编造函数名。宏存在只证明已登记名称，不证明资源完整或玩法可用。
- 新资料登记到 `docs/code-catalog.json` 的原有主题，保留环境、验证状态、历史失败与替代关系；不把未分类源码默认为已兼容。
- `SKILL.md` 保留任务选择、必要约束和专题路由；详细实现与复盘放进 `references/`，原创示例放进 `assets/` 或 `scripts/`。专题变化不要求重写 Skill 入口。
- 旧字段查询工具及 `docs/field-query*.md` 继续保留。不要因存在 HellForge 接口就删除离线查询，也不要宣称工具已经适配未验证的数据布局。
- 区分框架版本、MOD 版本和游戏构建，保留每个案例的真实验证状态。仅整理文档时不运行游戏、构建 MOD 或跑代码回归。
- 不提交游戏资源、商业模型、转储、私钥或用户原始日志。
