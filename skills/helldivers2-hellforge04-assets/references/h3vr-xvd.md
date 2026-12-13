# H3VR Unity 资源转 HellForge 0.5：XVD-1075 → 冰华

2026-12-13，FieldSupport 0.12.9，HellForge 0.5.0-beta / 引擎 2436b974 / SDK20 / 游戏 25480438。用户实机确认冰华显示和使用正常。此结论只覆盖该组合，不证明其他骨架、背包或任意 Unity 包直接兼容。

## 复现

1. 将 [转换源码](../assets/h3vr-xvd/) 复制到 HellForge 根目录下的 `development/XVD129/`。依赖 Python、UnityPy、numpy、scipy、Pillow、.NET 10 及本机 `app/cli/HellForge.Core.dll`。仓库不含任何模型、贴图、第三方插件或游戏文件；请自行准备有权使用的素材。示例针对 Nuigo_Ftrmarket / Sora101Ven 的 XVD 1075 Energy AMR 1.1.0。
2. 只将用户提供的包中的 `late_xvd_bo7wi` 放在脚本旁。小包是图标与元数据，不是主体。无需安装或执行 H3VR DLL。以下命令均从 HellForge 根目录运行：

```powershell
python development/XVD129/export.py
dotnet run --project development/XVD129/Xvd.csproj -- build
dotnet run --project development/XVD129/Xvd.csproj
```

3. `export.py` 输出模型中间文件与六套贴图；`-- build` 读取本地 `game/data` 生成 `development/XVD129/data`，无参数只回读检查。将生成的主档、`.gpu_resources`、`.stream` 一起放入目标 MOD 的 `data`，检查同档编号是否已占用。案例使用启动档 `9ba626afa44a3aa3.patch_17`，前一号已有独立外观。不要把脚本、Unity 文件或中间图贴进发布目录。
4. 仅为冰华的 `HfEntity` 增加 `.unit="liuli/field_support/ice_cannon/xvd1075"`，保留实体名和原基底。用当前 CLI `build-mod --mod <绝对目录>` 重编译，关游戏后将返回的 DLL 通过临时文件替换实装 DLL。检查发布 ZIP 与实装目录都包含新资源及正确 DLL。

## 最容易踩的坑

- 按 GameObject 层级累乘父节点变换再组装不同 MeshFilter，法线用逆转置并归一化。不要直接拼 Mesh 局部坐标；弹匣有多个互斥预制体，只取一套。镜片特效不作为实心几何。材质名重复时合并分组并调整索引起点。UV 的 V 翻转一次，三角面顺序按转换后法线核对。Unity 压缩法线从 A/G 还原，Alloy 不是直接可用的 MRA；本例按 R、1−A、B 重排。其他包先查通道。
- 区分原版实体与私有 Unit。此基底没有通用 `attach_muzzle` 名，使用实际节点哈希。保留原 39 个关节、局部与世界表、父子索引、bones、状态机、原 LOD 组和可见性。顶点从世界姿态变换至对应 mesh 的局部空间。使用原渲染映射确定 body，不能假定 body 等于 root。保留 5 个显示层级和 4 个阴影网格。LOD0/1/2 分别为 52258、30919、10781 三角面。
- 私有 Physics 的对应引用一起重定向。遍历依赖闭包时排除原版 Unit 和 Physics；首轮打包曾把两者重新带回。回读校验私有资源、骨架、网格名、材质与贴图，不能只看文件大小。`Program.cs` 中的 39 节点、6 材质等断言是本案例专用。
- 迁移到复合兵装和背包时重新检查源预制体、母体与背负动画、挂点及关联组件，禁止直接套用该模型变换常数。实测需分别覆盖军械库、投送、拾取、持握、换装、背负与远近切换，并对照原版物品。
