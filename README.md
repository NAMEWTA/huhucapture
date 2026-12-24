简体中文 | [English](docs/readme.en-us.md) | [Русский](docs/readme.ru-ru.md) | [Bahasa Indonesia](docs/readme.id-id.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/brand/huhucapture-logo-dark.svg">
  <img src="assets/brand/huhucapture-logo-light.svg" alt="huhucapture" width="560">
</picture>

# huhucapture

**huhucapture** 是 Windows、Linux 和 Apple Silicon Mac 上的截图、批注与录屏工具。框选屏幕区域后，可以给不同位置画框、编号并填上说明。复制或保存时，标记和右侧的完整说明会与截图合成一张图，适合提交 Bug、编写操作说明或做界面评审。

[下载最新稳定版](https://github.com/NAMEWTA/huhucapture/releases/latest) · [更新记录](CHANGELOG.md) · [提交问题](https://github.com/NAMEWTA/huhucapture/issues) · [开发文档](docs/readme.md)

![huhucapture 导出的范围批注示例，左侧矩形中的编号与右侧说明一一对应](docs/banner.png)

## 下载与运行

**Apple Silicon Mac** 支持 macOS 15 及以上的开发构建。请按 [Mac 构建与使用](docs/macos.md) 生成应用，启动后按 F1（部分键盘为 Fn+F1）截图。下面的稳定版下载表仅列已发布平台。

打开[最新稳定版](https://github.com/NAMEWTA/huhucapture/releases/latest)，在 **Assets** 中选择应用安装包。若要手动核对下载文件，可与同一发行的 `SHA256SUMS.txt` 比对。

| 平台 | 选择哪个包 | 如何启动 |
| --- | --- | --- |
| Windows x64，Windows 10 1809 或以上 | 文件名以 `-windows-x64-setup.exe` 结尾的安装器 | 关闭正在运行的旧版，运行安装器，再从开始菜单启动。 |
| Windows x64，便携运行 | 文件名以 `-windows-x64.zip` 结尾的便携包 | 完整解压到一个新目录，运行其中的 `huhucapture.exe`。不要只复制 EXE。 |
| Linux amd64，Ubuntu 24.04 构建基线 | 文件名以 `-linux-amd64.deb` 结尾的 DEB | 用系统包管理器安装，再从应用菜单或以 `huhucapture` 启动。 |
| Linux amd64，免安装运行 | 文件名以 `-linux-amd64.AppImage` 结尾的 AppImage | 给下载的文件添加执行权限，再运行该文件。 |

例如，下载 v0.0.3 的对应文件后，在下载目录执行下面其中一组命令。新版替换为实际文件名：

```sh
# DEB
sudo apt install ./huhucapture-v0.0.3-linux-amd64.deb
huhucapture

# AppImage
chmod +x ./huhucapture-v0.0.3-linux-amd64.AppImage
./huhucapture-v0.0.3-linux-amd64.AppImage
```

如果 AppImage 因 FUSE 无法启动，可试用 `APPIMAGE_EXTRACT_AND_RUN=1 ./huhucapture-v0.0.3-linux-amd64.AppImage`。这种方式仍需要主机满足系统库和桌面依赖。[平台支持](docs/platform-support.md) · [全部版本](https://github.com/NAMEWTA/huhucapture/releases)

### 第一次截图

1. 启动时不用设置快捷键。Windows 和 Linux X11 默认用 `F1` 截图，已有自定义快捷键仍然有效；也可从托盘菜单发起截图。没有可用托盘时，从应用的启动窗口进入。
2. 拖动选取范围。只需要原图时，点截图工具条上的 **完成复制** 或 **保存**；需要加标记时，点 **图像标记**。
3. 粘贴到目标应用，或到托盘菜单的 **剪切复制板** 找回归档。Linux Wayland 不会在启动时申请全局快捷键；需要时可在设置的快捷键页主动绑定。也可直接从托盘或启动窗口截图，采集画面的系统授权不受影响。

## 截图与说明，一起保存

### 范围批注

1. 在编辑器选择普通 **序号** 旁的 **批注**，在原图上向任意方向拖出一个矩形。
2. 松开鼠标，在右侧填写说明。支持多行；边框、左上角的小编号和说明条目自动使用同一颜色。
3. 点编号、边框或右侧条目可编辑文字。拖动编号或边框移动范围，拖动边角控制点调整大小。透明的矩形内部仍可继续绘图或放置另一条批注。
4. 保存或复制整图。收起说明栏只影响编辑界面，导出仍包含所有有效批注及完整说明。

单击或过小的误拖不会留下空框。删除批注后，其他条目的编号和颜色保持不变，编号可以不连续。导出保留原图像素，必要时增加画布高度或说明列数；超过尺寸或内存限制时，应用报告失败并保留编辑内容，不截断说明。[批注说明](docs/annotations.md)

## 功能

| 想做什么 | 应用入口和结果 |
| --- | --- |
| 截图、取色 | 选择区域，使用放大镜或拾色器，可复制 RGB、HEX、CMYK。 |
| 绘图标记 | 用矩形、椭圆、箭头、普通序号、线条、文字、马赛克或橡皮擦编辑截图。 |
| 把图贴在窗口上方 | 选区工具条点 **钉住**，也可在框选时按住 `Ctrl` 并松开鼠标。未选绘图工具时拖动图片可移动贴图，`Ctrl` + 滚轮缩放，`Esc` 或关闭按钮退出贴图。Wayland 窗口层级由合成器决定。 |
| 截取长页面 | 点 **长截图**，滚动内容后完成拼接。在不支持自动滚动的后端上，按提示手动滚动；Wayland 必须使用已授权的来源。 |
| 录屏 | 点 **录屏**，选择 GIF 或 MP4；MP4 可按实际设备选用系统声音和麦克风。停止后先完成编码再归档。 |
| 读取二维码 | 在截图工具条选择 **二维码识别**，识别后复制内容；应用不提供 OCR。 |
| 找回旧图或录屏 | 打开 **剪切复制板**，预览、再次复制或打开归档目录。 |

Windows 使用原生采集。Linux X11 直接从桌面采集；Wayland 通过桌面的 Portal 授权和 PipeWire 获取画面。全局快捷键、窗口定位和录制停止入口取决于桌面实际提供的能力。无法授权或取消时，该次采集不会继续。[平台限制](docs/platform-support.md) · [录制控制](docs/recording-controls.md)

## 剪切复制板：随时找回截图与录屏

完成截图、标记图或长截图的保存或复制时，成品会自动归档。录屏完成编码后才归档；即使随后取消另存为，也可以找回已归档的录屏。

- **存在哪里：**系统“文档”目录下的 `huhucapture`。采用操作系统提供的路径，包含重定向的文档目录。
- **如何命名：**本地时间 `YYYYMMDD-HHMMSS` 加 `.png`、`.gif` 或 `.mp4`。同秒同格式会追加 `-001` 等后缀，不覆盖前一份。在其他位置另存时，归档副本仍保留。
- **如何找回：**从托盘菜单打开 **剪切复制板**，或点截图工具条中二维码识别右侧的入口。图片可再次复制为图像，录屏可作为媒体文件粘贴到接受文件的应用。
- **清理会影响什么：**一键清除需要确认，只处理归档目录顶层、符合命名规则的媒体，优先送到系统回收站。不会递归删除子目录，也不会删除另存到其他位置的副本。Windows 无法回收时会再次询问。

归档失败会显示原因；截图保留可编辑状态，录屏保留可恢复的临时结果。[媒体历史与失败处理](docs/media-history.md)

### 常用操作

| 操作 | 快捷方式 |
| --- | --- |
| 开始截图 | `F1`（默认全局快捷键，可在设置更改，取决于桌面授权） |
| 保存整图 | 编辑器内 `Ctrl+S` |
| 复制截图或整图 | 框选后按 `Enter`。在编辑器内且未输入文字时，可按 `Ctrl+C`、`Enter` 或双击。 |
| 撤销或重做图形操作 | 非文字编辑状态下 `Ctrl+Z` / `Ctrl+Y` |
| 约束普通矩形、椭圆或直线 | 绘制时按住 `Shift` |
| 缩放钉图 | `Ctrl` + 鼠标滚轮 |
| 复制选区中的颜色 | `Ctrl+R`（RGB）、`Ctrl+H`（HEX）、`Ctrl+K`（CMYK） |

在文字或批注输入框中，`Ctrl+C` 复制选中文字，`Ctrl+S` 仍保存整图。按 `Esc` 结束输入后再复制整图。批注输入时的 `Ctrl+Z` / `Ctrl+Y` 不会撤销或重做整条批注。

## 命令行

以下以 PowerShell 和当前目录中的 Windows 便携包为例。Linux DEB 把 `.\huhucapture.exe` 换为 `huhucapture`，AppImage 使用其实际路径。

```powershell
# 一次性截图。结束本次交互及输出后退出
.\huhucapture.exe --auto-quit=true

# 框选后直接进入所选功能
.\huhucapture.exe --enter=pin
.\huhucapture.exe --enter=long
.\huhucapture.exe --enter=video
.\huhucapture.exe --enter=qr

# 只启动托盘或启动入口
.\huhucapture.exe --enter=tray
```

`--enter=qrcode` 与 `--enter=qr` 等效。`--enter=long --auto-quit=true` 等参数可以组合。这些命令仍需桌面交互；一次性实例不注册全局快捷键，也不接管已经运行的常驻实例。

## 配置与语言

在 **设置** 中调整语言、截图快捷键与自启动，并可打开媒体归档目录。各平台实际启用的能力和失败提示以设置页显示为准。

| 项目 | Windows | Linux |
| --- | --- | --- |
| 默认配置 | `%APPDATA%\huhucapture\config.json`；EXE 旁已有 `config.json` 时优先使用它。空文件也可启用旧式便携配置。 | Qt 用户配置目录中的 `huhucapture/config.json`；不写入 AppImage 的只读挂载目录。 |
| 界面语言 | 简体中文、英语 | 简体中文、英语 |

两端都可以用 `--portable-dir=<绝对可写目录>` 指定配置所在目录，例如 `.\huhucapture.exe '--portable-dir=D:\HuhuCaptureData'`。这不会把媒体历史从系统文档目录一并移走。语言加载、文件命名和英语回退见[语言文件说明](docs/languages.md)。

### 更新应用

在 **设置 → 关于** 下载当前安装形态对应的完整包。程序校验文件后将其保存到系统下载目录。也可从[发行页](https://github.com/NAMEWTA/huhucapture/releases/latest)直接下载，再按对应方式安装或解压。以关于页实际提供的更新操作为准。[更新下载、便携包更新与恢复](docs/updates.md)

## 开发与维护

Windows 和 Linux 共用 C++20 与 Qt 6 Widgets 应用。截图、编辑、归档与交互逻辑共用，平台采集和系统服务由各自的适配层提供。

仅验证共享核心需要 CMake 3.25+、Ninja 和 C++20 编译器，不需要 Qt。在仓库根目录运行：

```sh
cmake --preset core
cmake --build --preset core --parallel 2
ctest --preset core
```

`core` 不生成桌面应用。恢复锁定的 Qt、Rust 及平台依赖后，Windows 使用 `qt-application-windows`，Linux 使用 `qt-application-linux`。完整命令、依赖版本和包验证见[构建与发布](docs/building.md)。

| 要做什么 | 从这里开始 |
| --- | --- |
| 理解模块、数据流和平台边界 | [架构](docs/architecture.md)、[Qt 应用](docs/qt-application.md)、[数据保护](docs/runtime-boundaries.md) |
| 核对编辑、归档或界面设计规则 | [批注](docs/annotations.md)、[媒体历史](docs/media-history.md)、[界面设计](docs/design.md) |
| 构建、打包或验证桌面行为 | [构建说明](docs/building.md)、[Qt 打包](docs/qt-packaging.md)、[验证指南](docs/validation.md) |
| 提交修改 | [贡献指南](CONTRIBUTING.md)、[工程约定](docs/conventions.md)、[协作约定](AGENTS.md) |

[文档地图](docs/readme.md)收录其余专题。提问题时，建议附上版本、安装包类型、系统版本、复现步骤和报错；Linux 再注明 X11 或 Wayland。如需截图，先遮盖敏感内容。

## 致谢与许可

感谢 [xland / ScreenCapture](https://github.com/xland/ScreenCapture) 与 [Ling](https://github.com/xland/Ling) 的原作者和贡献者提供早期基础。

huhucapture 由 [NAMEWTA](https://github.com/NAMEWTA) 维护，属于 [huhu](https://github.com/NAMEWTA/huhu) 品牌家族。标志和资源使用见[品牌说明](docs/brand.md)。项目源码采用 [MIT 许可](LICENSE)；分发请保留适用的[第三方通知](third_party/NOTICE.md)和许可材料。
