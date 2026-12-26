<p align="center"><img src="Assets/AppIcon.png" width="100" alt="PawCursor 黑猫图标"></p>
<h1 align="center">PawCursor</h1>
<p align="center">移动鼠标，小猫追着红点跑。按住拖动，它就推起毛线球。</p>
<p align="center">
  <a href="https://github.com/EightOrange/PawCursor/releases/latest/download/PawCursor-Windows-x64.zip"><b>下载 Windows x64</b></a>
  · <a href="https://github.com/EightOrange/PawCursor/releases/latest/download/PawCursor-macOS-arm64.zip"><b>下载 macOS Apple 芯片版</b></a>
  · <a href="https://github.com/EightOrange/PawCursor/releases/latest">版本与校验值</a>
</p>

![黑猫追红点、橘猫推毛线球、银灰猫睡觉的三种动画演示](Assets/preview.gif)

可在黑猫、橘猫和银灰猫之间切换，一次显示一只。红点中心是实际点击位置，小猫和毛线球都允许鼠标穿透。需要精确选字时，勾选「保留系统指针」就能继续使用原来的箭头和文本光标。

## 开始使用

| 平台 | 启动 | 菜单和退出 |
| --- | --- | --- |
| Windows 10 2004 及以上，x64 | 解压后运行 `PawCursor.exe`，无需安装运行时 | 右键任务栏通知区域的猫咪图标，双击暂停或继续 |
| macOS 14 及以上，Apple 芯片 | 解压后把 `PawCursor.app` 拖入「应用程序」再打开 | 点击屏幕顶部的猫咪图标，选择暂停、继续或退出 |

Windows 版未进行代码签名，macOS 版使用临时签名，未经 Apple 公证。请从本仓库 [Releases](https://github.com/EightOrange/PawCursor/releases) 下载，并对照同一版本的 `SHA256SUMS.txt` 核对压缩包。若安全策略禁止运行，可以审查源码后自行构建。

## 和猫咪互动

| 操作 | 动作 |
| --- | --- |
| 缓慢移动或快速拉开距离 | 小猫从走路切换到奔跑 |
| 单击左键、右键、中键 | 分别用左爪、右爪、双爪拍一下 |
| 按住左键拖动，再松开 | 小猫推球，松开后毛线球滚动淡出 |
| 滚动滚轮、快速左右晃动 | 翻滚、转圈摔倒 |
| 在菜单里选择「摸摸猫咪」 | 小猫转身撒娇 |
| 停下鼠标 | 坐下、趴下、打盹，再移动时醒来 |

两端都有小、中、大三档尺寸。Windows 动画最高 60 FPS，低占用模式最高 30 FPS，睡眠时降到 10 FPS。macOS 默认最高 120 FPS，低占用模式最高 60 FPS。实际帧率受显示器和系统负载影响。悬停在托盘或菜单栏图标上可以查看最近的帧率。

## 指针与隐私

- Windows 默认临时替换常用指针，拖动时隐藏红点。暂停或退出会重载当前指针方案。启用红点时，第二个同名进程负责在主程序异常退出时尝试恢复指针。请避免同时运行多个替换系统指针的工具。
- 如果想从启动起就保留系统指针，可在解压目录运行 `.\PawCursor.exe --keep-pointer`。它只对这次运行生效。Windows 识别到远程桌面会话时也会保留原指针。
- 如果两个进程都被强制结束，请在解压目录运行 `.\PawCursor.exe --restore`，或打开 `main.cpl` 在「指针」选项卡重新应用当前方案。
- macOS 在检测到已知远程输入时保留系统指针，必要时可手动勾选「始终保留系统指针」。后台隐藏箭头和高刷绘制沿用上游的非公开接口，系统升级后可能回退。独占全屏和自绘指针的应用表现可能不同。
- 程序离线运行，鼠标位置、点击和滚动仅在本机内存中用于动画。不会保存或上传轨迹。Windows 偏好存放在 `%LOCALAPPDATA%\PawCursor\preferences.txt`，macOS 使用独立的 `io.github.eightorange.pawcursor` 偏好域。

## 从源码构建

### Windows

安装带 C++ 桌面开发工具和 Windows SDK 的 Visual Studio 2022，以及 Node.js 和 npm。使用 PowerShell 在仓库根目录运行以下命令。

```powershell
.\Windows\build.ps1
```

脚本按锁文件安装绘图依赖，用同一套猫咪模型生成动画帧，再将它们嵌入原生程序。离屏自测通过后输出 `dist/PawCursor-Windows-x64.zip`。仅改 C++ 时可用 `.\Windows\native\build.cmd quick` 复用已生成的资源。

```powershell
$p = Start-Process .\dist\native\PawCursor.exe -ArgumentList '--self-test' -Wait -PassThru
$p.ExitCode
Start-Process .\dist\native\PawCursor.exe -ArgumentList '--benchmark' -Wait
Get-Content .\benchmark.txt
```

自测检查资源解码、菜单、输入状态、偏好解析和恢复进程启动，成功返回 0。基准测试用约 10 秒模拟移动、拖动和翻滚，报告离屏绘制调度帧率。两种模式都不会替换系统指针。

### macOS

使用 Xcode 或包含 Swift 的命令行开发工具，在 Mac 上运行以下命令。脚本按当前架构编译。

```sh
zsh build.sh
ditto -x -k "dist/PawCursor-macOS-$(uname -m).zip" dist
dist/PawCursor.app/Contents/MacOS/PawCursor --self-test
open dist/PawCursor.app
```

[手动构建流程](https://github.com/EightOrange/PawCursor/actions/workflows/macos.yml) 生成 Apple 芯片版，解压检查架构、资源和签名。Apple 芯片主机直接运行发布包自测。Intel 主机交叉编译 ARM64 包，再用同一源码和资源构建本机版本运行交互自测。流程只上传 ARM64 压缩包。

## 来源与许可

PawCursor 基于 [SpaceX-Vision/CatCursor](https://github.com/SpaceX-Vision/CatCursor/tree/d3b79dc2b3485dbce6aaf77b1a346c26fc9a3f5e) 二次开发，沿用其猫咪骨架、动画、毛线球和平台实现。感谢 CatCursor contributors。

本项目增加了银灰虎斑猫、菜单互动、Windows 保留系统指针和低占用选项，使用独立的应用标识、图标和偏好设置。源码和发布包均保留上游 [MIT 许可证](LICENSE)。
