# BFV 2.3.1 的 HellForge 0.4 音频与设置适配

hf.5增加自制战备来源和中文名称目录，见[自定义击杀来源](BFV_CUSTOM_SOURCES.md)。声音适配成功不代表名称归属完整。

2026-11-29。适用SDK16、游戏构建25480438。命中/击杀事件与音频设备是不同依赖；BSL/Chef能发现脚本，不代表具备MDL3音频或HD2Data战斗接口。

## 无击杀声音的已证实原因

本机原生适配器独立使用XAudio2，Lua私有桥负责转发。任务日志反复报告`format kill: invalid or already active audio format`，不能先猜成声音太小、击杀归属或其他HUD抢事件。

原脚本仍把数据命名为`AUDIO_MP3_HEX`和`asset.hex`，实际存储的是Base64编码的WAVEFORMATEX头和音频块。格式头`AgACAIC7...`解码后为MS ADPCM、双声道48kHz、每块524字节。旧适配器只按十六进制解码，因此音库注册一开始就失败。

修复遵循实际内容而非字段名。由格式头识别Base64或十六进制，音库记录编码类型，后续音频块使用同一种编码，避免全零Base64文本被误认成十六进制。Base64使用Windows系统`CryptStringToBinaryA`严格模式；保留编码长度、解码长度、WAVEFORMATEX扩展长度与音频块对齐检查，不用静音占位或另一套音效替换原素材。

已通过正式原生格式注册/上传函数检查所有内嵌BF1、BF5、BF6音效，未打开音频设备、未启动游戏。此次实际发声仍待用户确认，不把解码成功写成实战通过。

## 设置入口与误判

Chef 1.5.4提供兼容的`ModOptionsMenu`，F9可以打开BFV设置。BFV主页面是“战地5命中与击杀反馈”；本适配器给其他页面加`BFV - `前缀，便于从平铺分类中辨认。

| 页面 | 相关选项 |
| --- | --- |
| 主设置 | 击杀音效风格，选择BF1、BF5、BF6；图标风格是另一项，不控制音效。 |
| BFV - 03 音效设置 | 击杀、命中、得分音量相互独立；0关闭对应声音，播放间隔会丢弃间隔内的新声音。 |
| BFV - 02 击杀与命中 | 轻型、中型、重型、飞行单位各自的反馈开关。轻型默认可能关闭，即使音频修复也不会播放轻型击杀声。 |
| BFV - 06 预览与测试 | 无需进入任务，手动触发各类击杀反馈；仍由用户启动游戏验证。 |

得分语言与设置界面语言不是同一个原版配置。MDL语言接口缺失时，私有适配器沿用用户显式选择的简体/繁体得分语言；不修改Chef全局语言，也不注册假MDL3。Chef绑定的`category`只接受字符串，原BFV传入函数会报`invalid binding category`；在BFV私有代理中求值即可，不需要修改加载器。

保留用户的音量、分类开关和音效风格；不要为了听到声音把全部偏好重置。调查时区分持久配置与会话内隔离副本，本机持久文件在`userdata/environment/Local/BFV_FEEDBACK.ini`。

## 部署与检查

松散`BFV-HellForge.lua`是可读构建产物，游戏运行的是`data/9ba626afa44a3aa3.patch_0`里的Lua资源；只改松散文件不会生效。手工维护`hellforge_adapter.lua`、`hellforge_settings.lua`、`hellforge_text.lua`和原生`src/bfv_hellforge.c`，由现有`development/BFV-Feedback-work/build.py`重建档案，再用HellForge CLI编译并复制实际DLL。

离线检查不能把全部音频API都桩成`return true`。本次新增C检查桥，直接执行正式的`lua_audio_format`与`lua_audio_upload`，由Lua逐个传入真实内嵌素材，才暴露并覆盖编码不匹配。现有界面和事件检查继续使用少量桩即可，不必启动游戏或广泛回归。

原包附带的隐藏原生HUD补丁会替换共享纹理、材质甚至字符串；本机已撤下这些可选覆盖，勿为音频修复重新启用。像素字体只包裹BFV私有Gui接口，不能替换全局`stingray.Gui`。
