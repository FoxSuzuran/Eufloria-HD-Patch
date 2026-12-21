# 《真菌世界 HD》高清汉化补丁

[English](README.md) · [下载补丁](https://github.com/FoxSuzuran/Eufloria-HD-Patch/releases) · [更新记录](CHANGELOG.md) · [问题反馈](https://github.com/FoxSuzuran/Eufloria-HD-Patch/issues/new?template=bug-zh.yml)

适用于 Steam 版 **Eufloria HD**。在 2K 和 4K 下优化文字、幼苗与星球，保留原版的柔光和动画。游戏里可以随时切换中英文，框选多颗小行星，一次派出幼苗。

**补丁仍在测试中。** 欢迎[提交 Issue](https://github.com/FoxSuzuran/Eufloria-HD-Patch/issues/new/choose) 反馈问题或提出建议，也欢迎通过 [PR](https://github.com/FoxSuzuran/Eufloria-HD-Patch/pulls) 修复 Bug、润色译文或完善文档。

| 离线安装器 | 4K 下的 Mod 选项 |
| --- | --- |
| ![中文安装器和示例 Steam 目录](docs/images/installer-zh.png) | ![3840 × 2160 下的中文 Mod 选项](docs/images/panel-zh.webp) |

## 安装与更新

面向 **Steam 版 1.2.1.531**。

1. 退出游戏。如果装过其他汉化或画面补丁，先用对应的还原功能恢复原版。
2. 从 Releases 下载 `EufloriaHD-Patch-版本号.zip`，解压后运行 `EufloriaHD-Patch.exe`。
3. 确认目录里有 `EufloriaHD.exe`，点击 **安装补丁** 或 **更新补丁**。生成资源时可以取消。
4. 点击 **启动游戏**。首次启动时，中文 Windows 默认使用简体中文，其他系统语言默认使用英文。游戏会记住你在 **Mod 选项 → 语言**（**Mod Options → Language**）里的选择。安装器语言单独设置。

安装器内置补丁所需的中文字形，首次安装时会在本机离线生成整套高清资源。后续更新会复用未变化的资源。需要重新生成全部文件时，点击 **… → 完整重建**。

![中文主菜单](docs/images/title-zh.webp)

## 游戏内设置

主菜单中，**Mod 选项** 在退出按钮上方。关卡里按 **Esc** 也能找到它。点击选项两侧的箭头，或用键盘上下键选行、左右键调整。

| 设置 | 用法 |
| --- | --- |
| 语言 | 文字立即切换，“确定”和“全部”按钮在下次载入关卡时更新。汉化覆盖 588 条文本，包括 25 关剧情和 8 场遭遇战。 |
| 显示模式和分辨率 | 可选窗口尺寸或无边框全屏。全屏使用桌面分辨率，桌面设为 3840 × 2160 即可使用 4K 全屏。 |
| 画质 | 自动按分辨率选择抗锯齿级别。“高”优先使用 2× MSAA，“极高”优先使用 4×。重启游戏后生效。 |
| 鼠标指针 | **F8** 可在系统指针、游戏内主题和黑白箭头之间切换。 |
| 快速派遣 | 从己方星球拖到目标，松手派出幼苗。按住 **Alt** 可调节数量。 |
| 框选小行星 | 从空白处拖框，绿圈会标出视野内有己方幼苗可派遣的星球，不限星球归属。松开后单击目标。按住 **Shift** 或先按 **B** 可从星球上开始拖框。右键或 **Esc** 取消。 |

## 还原和恢复

请保留游戏目录里的 `EufloriaHD.Patch.backup` 和 `EufloriaHD.Patch.txt`。退出游戏，运行安装器，点击 **还原原版**。备份和 `EufloriaHD.Patch.ini` 偏好设置会保留。若替换文件时发生中断，重新打开安装器，点击 **恢复中断的操作**。

若安装后手动改过补丁文件，请先另存自己的改动。备份损坏时，先另存其他模组，再使用 Steam 的文件完整性验证恢复游戏。

## 从源码构建

准备 Windows x64、PowerShell 7、CPython 3.12 x64 和同时支持 x86、x64 的 LLVM-MinGW。把工具链的 `bin` 目录加入 `PATH`，或使用 WinGet 安装。以下命令在项目根目录运行。

```powershell
py -3.12 -m venv .work/pack-env
./.work/pack-env/Scripts/python.exe -m pip install -r patch/requirements.txt
./patch/package.ps1
./.work/pack-env/Scripts/python.exe patch/test_release.py --smoke
```

首次构建会下载固定版本的 SDL、FreeType、ncnn、Real-ESRGAN 模型和 Noto Sans SC 字体，缓存到 `.work`。构建时用 Python、Pillow 和 fontTools 准备译文、绘制图标和裁剪字库。玩家运行的是内嵌 32 位 SDL 组件的 64 位原生安装器。EXE 和 ZIP 输出到 `release`。

去掉 `--smoke` 可在临时副本中测试安装、增量更新和还原，需要本机有受支持的 Steam 原版或备份。维护译文请查看 [zh-CN.tsv](patch/zh-CN.tsv) 和[翻译说明](patch/翻译说明.md)。

安装器命令行支持 `install`、`rebuild`、`restore` 和 `recover`。成功时退出码为 0，可通过 `--log` 指定 UTF-8 日志。

```powershell
$job = Start-Process -Wait -PassThru -WindowStyle Hidden -FilePath .\release\EufloriaHD-Patch.exe -ArgumentList 'install --game "C:\SteamLibrary\steamapps\common\Eufloria HD" --log install.log'
$job.ExitCode
```

## 发布与许可

- 同步更新 `VERSION` 和 [CHANGELOG.md](CHANGELOG.md) 顶部条目。

- [GitHub Actions](.github/workflows/windows.yml) 在推送、拉取请求和手动运行时构建并测试安装包。推送与版本号一致的标签后，自动发布对应版本说明和 ZIP。

- 补丁原创代码使用 [MIT 许可证](LICENSE)。游戏及其素材的权利归原权利人所有。

- 安装器从玩家本机的游戏文件生成高清资源。发布包附带 SDL、FreeType、ncnn、Real-ESRGAN、LLVM-MinGW 运行库和 [Noto Sans SC](patch/NotoSansSC-OFL.txt) 的许可说明。

## AI 说明

GPT 6.3 Astra 参与了补丁代码的编写与调试、游戏汉化和文档撰写。