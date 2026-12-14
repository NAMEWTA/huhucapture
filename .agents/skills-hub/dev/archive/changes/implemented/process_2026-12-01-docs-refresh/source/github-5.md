# Issue #5 · [重构计划] 统一 C++20 + Qt 6：Windows / Linux amd64 全功能迁移、安装分发与局域网互传

- GitHub · https://github.com/NAMEWTA/huhucapture/issues/5
- ID · `6596710395`
- 作者 · `@NAMEWTA`
- 状态 · `closed` / `completed`
- 创建 · 2026-11-25T03:43:48Z
- 更新 · 2026-11-29T07:47:00Z
- 抓取时间 UTC · 2026-12-01T07:21:09+00:00
- 完整讨论 · 13/13

## 原始正文

# C++20 + Qt 6 统一重构实施 Plan

> 计划日期：2026-11-25。核对基线：main [0efaf45aae1062436da8238814bba17c325fe4d3](https://github.com/NAMEWTA/huhucapture/tree/0efaf45aae1062436da8238814bba17c325fe4d3)，当前稳定版 [v0.0.5](https://github.com/NAMEWTA/huhucapture/releases/tag/v0.0.5)。
>
> 用户已选择 C++20 + Qt 6 方向。本 Issue 是供开发者认领的完整重构计划；当前仅发布 Plan，没有实施迁移、提交重构代码或发布版本。下文目录、接口、预算和验收项是实施要求，不表示已经实现或测试通过。

## 0. 与现有 Issue #4 的关系

关联计划：https://github.com/NAMEWTA/huhucapture/issues/4

本 Issue 作为统一架构重构的总计划，覆盖现有 Windows 功能、Linux amd64 适配、局域网媒体互传、安装与升级交付。#4 继续提供 Linux/LAN 的专题研究与协议细节，两者不各自实现一套服务。

| #4 的既有条款 | 本计划采用的处理 |
| --- | --- |
| Windows 保留 Ling，Linux 单独使用 Qt；Qt 只进入 Linux 目标 | **替换**：Windows/Linux 共用 Qt 6 Widgets、自定义编辑画布、控件、状态和布局；完成后移除 Ling/Yoga 的生产依赖 |
| Windows MSBuild 与 Linux CMake 分别维护生产源清单 | **替换**：CMake 为两端唯一生产构建定义，平台脚本只提供一致入口 |
| Version.props 继续作为唯一手写版本源 | **替换**：迁移到平台中立的 build/version.json，生成 RC、版本头、包元数据；过渡 props 也必须生成 |
| Windows 必须继续单裸 EXE、固定五项发布资产 | **替换**：完整安装包/便携包、平台产物清单；明确旧更新器过渡，不能发布缺 DLL 的裸 EXE |
| Windows DXGI/D3D11/MF/WASAPI、已有核心算法和媒体规则 | **继承并解耦**：优先保留已存在的能力，修复发现的错误；不因统一 UI 强制改用 Qt Multimedia |
| #4 的 Portal、PipeWire、权限、目录、传输会话、TLS、文件租约和无覆盖导入要求 | **继承**：本文补充统一 Qt 后的适配方式 |
| #4 的 LocalSend 双端互传、官方客户端互操作与验收边界 | **继承**：纳入本计划 P10，协议专题以 #4 第 6–10 节为依据 |

本计划中明确的新决策优先于 #4 的旧双 UI 架构描述。#4 的兼容性和数据保护要求不会因换框架自动消失。

## 1. 产品目标、范围与完成标准

### 1.1 必须交付

1. 一个统一的 C++20 原生桌面应用：Windows x64 与 Linux amd64 使用同一套 Qt UI、编辑规则、媒体服务和用户操作语义。
2. 完整保留当前截图、九工具、范围批注、完整导出、钉图、长截图、GIF/MP4、音频、二维码、托盘、快捷键、语言、历史与更新能力。
3. Windows 完整安装包和便携 ZIP；Linux DEB 安装包和 AppImage。干净目标机器无需安装开发工具即可使用。
4. 历史媒体可以在同一可达局域网内选择指定设备发送，接收方确认后归档；Windows↔Linux、同平台互传均验证。
5. 紧凑、一致的设置、历史、编辑与传输交互；双屏混合 DPI 拖动不能回弹、闪回或错位。
6. 可复现的固定依赖、同源双平台构建、完整发行资产、准确的 upstream 归属，以及小写 docs/ 下的工程文档。

### 1.2 “一致”的可验证定义

- **功能结果一致**：图形/编号/文本、导出完整性、媒体格式、默认值、命名、归档、复制、发送和失败保留结果一致。
- **交互一致**：操作顺序、工具含义、键盘意图、控件密度、选择/取消/错误状态一致；系统原生授权由系统展示。
- **性能有依据**：同硬件同场景测量，保留高频路径资源复用；不能以降低帧率、减少批注、降低图像分辨率或关闭校验换取“达标”。
- **平台差异显式**：通用 Wayland 不提供的任意顶层定位、全局窗口枚举或未经授权的输入注入，不伪装为支持；给出真实能力状态和可执行流程。
- **原图与排版分开验收**：未被标记修改的原图区域保持像素/alpha；文字区域保持完整、层级、边界和可读性，不要求不同系统字体栅格化后的整图哈希相同。

### 1.3 范围约束

首批只做 Windows/Linux x86_64；不扩展 macOS、手机、ARM64、云同步、账号体系、OCR、任意目录同步、远程控制或新的插件平台。LAN 首版以单条归档媒体发送为发布门槛；批量发送作为 P10 明确后续子任务，不用它阻塞基础闭环，也不宣称已交付。

保留原生单应用进程；应用运行不依赖 Python、Node、Flutter、外部 LocalSend CLI 或系统安装的 FFmpeg 命令。安装器、系统文件管理器和桌面 Portal 属于分发/系统服务边界。

## 2. 已确定的架构与支持基线

| 编号 | 决策 | 理由与约束 |
| --- | --- | --- |
| D01 | C++20 + Qt 6 Widgets + 自定义画布 | 延续现有 C++ 能力；统一所有生产窗口，不维护 Windows/Ling 与 Linux/Qt 两套界面 |
| D02 | Qt 6.12.1 作为起始锁定候选 | 核对日期下已发布；P00 固定来源、SHA/哈希与编译参数并完成 ABI 原型；实现期间升级须独立评审 |
| D03 | Qt Core/Gui/Widgets/Network/Svg；Linux 增加 DBus/Wayland 与 Portal 适配 | 不引入 Qt WebEngine；QML/Quick 不进入首版主线；Qt Test 只链接测试 |
| D04 | Windows 保留 GDI/DXGI/D3D11/MF/WASAPI 后端 | 统一 UI 不要求替换成熟媒体路径；去除 Ling/PCH/窗口对象依赖 |
| D05 | Linux X11 + Portal/PipeWire 两类后端 | 实际会话与能力探测；XWayland 显示成功不等于 Wayland 桌面可采集 |
| D06 | Linux 优先直接复用 libportal 0.11.0 + libportal-qt6 | 复用官方请求/会话包装；异步优先，同步FD获取等接缝单独处理；仅缺失字段做窄适配，不重新写完整 Portal 栈 |
| D07 | Linux 编码主线为固定 FFmpeg 9.0.2 API + gifski | 捕获、音频、编码分层；硬件加速后仍有经过验证的 H.264 软件兜底；不同时维护完整 GStreamer 第二套主线 |
| D08 | LocalSend 官方 Rust core + 项目薄 C ABI | 沿用 #4 的官方核心复用路线；五类适配和 Rust/CRT 原型是接入门槛，不直接假定上游提供稳定 C SDK |
| D09 | CMake + Ninja/presets 为唯一构建定义 | 显式源清单和目标依赖；本地与 CI 同入口 |
| D10 | Qt 动态库随完整包部署 | 常规 Windows 构建使用与 Qt 一致的 CRT；不继续套用旧“所有目标 /MT、只能裸 EXE”的规则 |
| D11 | 单一 build/version.json + releases/publish.json 发布声明 | 版本事实与发布意图分开；运行时、RC、Linux 包、下载清单均生成 |
| D12 | 保留媒体和用户配置，最终删除旧 UI 实现 | 不建立永久 new/v2/qt-app 平行项目；短期旧构建仅用于迁移对照 |

### 2.1 首批支持矩阵

| 环境 | 首批基线/交付 | 必需验收 |
| --- | --- | --- |
| Windows x64 | Windows 10 1809+、Windows 11；安装包 + 完整便携 ZIP | Windows 10 最低声明环境与主流 Win11；物理双屏混合 DPI、实际显卡和音频 |
| Linux 构建根 | 固定 Ubuntu 24.04 amd64 构建镜像、GCC 13/C++20；Qt 和私有适配依赖同源构建 | 镜像 digest、工具版本、实际 GLIBC/GLIBCXX 符号需求及依赖清单 |
| Ubuntu 24.04 LTS | GNOME Wayland 与真实 X11 会话；DEB/AppImage | 截图、录屏、输入、权限、桌面入口、音频与复制 |
| Ubuntu 26.04 LTS | GNOME Wayland；DEB/AppImage | Portal 版本协商、快捷键、包安装/升级/卸载 |
| Kubuntu 26.04 LTS | Plasma 6 Wayland；DEB/AppImage | 相同能力清单，重点验证分数缩放、多屏、窗口和剪贴板 |
| 其他发行版 | 用户可尝试，按证据扩展支持表 | 未验收前不写“支持所有 Linux”；rpm/Flatpak 不属于首发资产 |

Qt 当前官方 Windows 基线为 1809，现版 README 的 1803 支持不能原样承诺。P00 必须将变化写进平台支持、安装要求和升级说明；1803 用户继续取得旧版，不把新包标成兼容。

Windows 初始编译目标采用 Qt 官方支持的 MSVC 2022/v143 组合，安装 VS2026 亦可选装匹配工具集；不能因为当前项目使用 v145，就默认与所选 Qt 二进制完全相容。若统一使用 v145，必须同源构建 Qt/依赖并增加 ABI/CRT 验证，不能混用后跳过门槛。

Linux 不仅按文件扩展名判断兼容性。AppImage 中的 Qt、FFmpeg、libportal-qt6、libstdc++ 等必须来自同一受控部署树；宿主提供 Portal/PipeWire 服务、GPU 驱动和音频会话。首版不声称 Ubuntu22.04、Debian12 或低于实际 ELF 要求的系统可运行。

官方依据：

- https://www.qt.io/blog/qt-6.12.1-released
- https://doc.qt.io/qt-6/supported-platforms.html
- https://releases.ubuntu.com/26.04/
- https://www.kubuntu.org/news/kubuntu-26-04-release-notes/

## 3. 现有功能合同与需求追踪

以下编号是后续任务/PR/验收的稳定引用，不能只验证按钮存在。

| ID | 必须保持的行为 | 主要验收 |
| --- | --- | --- |
| F01 启动/CLI | 普通启动截图；托盘/自启不弹截图；F1 默认；旧默认 Ctrl+Alt+A 迁移，自定义键保留；保留 --auto-quit、--auto-start、--enter=pin/long/video/qr/qrcode/tray 和现有一次性实例语义 | 参数矩阵、单实例动作转发、键冲突回滚、退出清理 |
| F02 截图 | 虚拟桌面与负坐标、四向选区、八点调整、窗口吸附、放大镜、像素取色；Ctrl+H/R/K/P 分别复制 HEX/RGB/CMYK/坐标（Wayland绝对坐标能力例外见8.3）；方向键像素移动 | 100/125/150/200% 与混合比例、旋转/热插拔、边界裁剪 |
| F03 贴图 | 多独立贴图窗口、原图坐标、鼠标锚定缩放、既有编辑/纯图切换与保存复制 | 跨屏移动、失焦、关闭、缩放后命中；无意外抢焦点 |
| F04 九工具 | 矩形、椭圆、箭头、普通序号、范围批注、自由线条、文字、马赛克、橡皮；保留填充/轮廓/颜色/Shift 约束/粗斜体/参数范围与默认值 | 每工具创建、选择、移动、调整、删除、撤销重做 |
| F05 编号与语义 | 普通序号按活动最大序号+1；批注稳定 ID 永不复用/不重着色；批注边框与徽章同色；透明内部不抢嵌套命中 | 删除/撤销/重做/清除 redo 分支；丢失 capture |
| F06 完整导出 | 一个共享备注编辑器；完整中文/多行/长URL/空备注占位；先排版再扩高/分列；原图在左上不缩放；预算不足整体失败并保留编辑状态 | 透明图、45条批注、多列、大ID、短图、文字超长、失败不覆盖 |
| F07 长截图 | 复用 ScrollStitch 匹配与增量追加；保留采样、等待/重试/停止/最大高度规则；停止或取消保存保留最后完整图 | 不逐步复制整张累计图；静止、到底、内存不足、快速滚动 |
| F08 MP4 | 默认30 FPS、120分钟上限；HEVC→H.264可用性回退；系统声默认开/麦克风默认关；无声/系统/麦克风/双源 | 实际编码、帧时间、设备变化、立即停止、重复启停、长时同步 |
| F09 GIF | 默认16 FPS、6分钟上限，沿用当前gifski质量/速度/循环；GIF无音频 | 到时停止、finish错误、透明/像素转换、大小与质量对照 |
| F10 归档 | 实际 Documents/huhucapture；YYYYMMDD-HHMMSS 与 -001 等冲突后缀；只管理完整顶层时间戳 PNG/GIF/MP4 | 不覆盖、不同步改写用户原件、先finalize后归档 |
| F11 历史/复制 | 每页20条现有语义、按需缩略图和视频封面；图片真实图像格式，视频真实文件引用；定位文件；清空先确认且仅受管媒体 | 忙剪贴板、关闭窗口、外部删除、回收失败、部分成功；原件不当缓存 |
| F12 设置/语言 | 三个既有设置页、统一弹层、保存即生效、六语言/UTF-16 BOM、内置英语回退、目录优先级 | 中文IME、缺键/坏JSON、长译文、便携优先、不抹未知字段 |
| F13 QR | 复用 quirc、多码、镜像/ECC 重试；UTF-8与Shift-JIS等现有编码行为明确迁移 | 中文/日文/镜像/多码/无结果；不增加OCR |
| F14 更新/分发 | 用户点击即下载最新稳定版，即便相同版本；实际Downloads、长度/哈希/平台版本校验、重名不覆盖；关页面任务继续 | 发行格式过渡、缺资产、下载中断、退出、完整包可运行 |
| F15 LAN | 选定归档媒体→设备→确认→流式传输→完整验证→接收归档→成功；关闭窗口不等于取消任务 | 双平台双向、拒绝/取消/断网/磁盘满/重名/源被占用 |

源码基线入口（固定 SHA）：

- 总体约束：https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/AGENTS.md
- 核心：https://github.com/NAMEWTA/huhucapture/tree/0efaf45aae1062436da8238814bba17c325fe4d3/src/core
- 编辑与形状：https://github.com/NAMEWTA/huhucapture/tree/0efaf45aae1062436da8238814bba17c325fe4d3/src/editor
- 录制：https://github.com/NAMEWTA/huhucapture/tree/0efaf45aae1062436da8238814bba17c325fe4d3/src/recording
- 历史：https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/services/MediaHistory.cpp
- 更新：https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/services/Update.cpp
- 当前验证：https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/docs/validation.md

## 4. 复用/复刻清单与来源

执行顺序：本项目已有实现 → 已有依赖 → 官方成熟库/示例 → 同类开源产品的必要模块 → 最小适配代码。每个实际引入项登记“源 URL + commit/tag + 文件 + 许可 + 复制/链接/仅参考 + 本地修改理由”，禁止只写“参考某项目”。

| ID | 来源、固定定位与复用方式 | 用途与边界 |
| --- | --- | --- |
| R01 | 本项目固定基线及已继承的 ScreenCapture：https://github.com/xland/ScreenCapture/tree/5e4713e2fbe333873abff911424a212923489ccd | 直接保留截图/编辑/媒体规则与测试；来源不因移除Ling而删除 |
| R02 | Qt 6.12.1：https://github.com/qt/qtbase/tree/5af1a37e31a869cd6eb8a73d82e2c71a450e6634 | 直接依赖 Widgets、模型/视图、QPainter/QTextLayout、系统剪贴板/目录/网络；锁定模块、二进制或源码哈希 |
| R03 | Flameshot 捕获：https://github.com/flameshot-org/flameshot/blob/dcc3bd3175495e04832c4aac0868f1dd15aba2ca/src/utils/screengrabber.cpp | 研究Qt截图/多屏/Portal交互；GPL-3.0，复制前记录许可兼容；不照搬全局1GiB图像限制、嵌套事件循环或空wayland:句柄 |
| R04 | ksnip 后端工厂：https://github.com/ksnip/ksnip/blob/059f022cb9c4bdd30d3e8311eb9199ca92fed4f3/src/backend/imageGrabber/ImageGrabberFactory.cpp | 该文件GPL-2.0-or-later；复用平台策略分派思路，必要代码经许可审查后受控移植；不整体带入GNOME/KDE私有实现 |
| R05 | ksnip 剪贴板：https://github.com/ksnip/ksnip/blob/059f022cb9c4bdd30d3e8311eb9199ca92fed4f3/src/gui/clipboard/ClipboardAdapter.cpp | Qt剪贴板事件/图像流程；该文件GPL-2.0-or-later；本项目还要补视频URI和Windows多格式 |
| R06 | libportal 0.11.0：https://github.com/flatpak/libportal/tree/fc4d62cfe131e8494c82f597f92b2234d584c367 | 优先动态依赖官方Qt6/异步Portal适配；LGPL-3.0-only；Qt6 parent后端涉及私有头，必须与固定Qt同源编译并隔离 |
| R07 | PipeWire 1.6.11 视频示例：https://github.com/PipeWire/pipewire/blob/4287f31510771fc999f8a58a024c81ca10b8d55f/src/examples/video-play.c | 可复制MIT示例的协商、取帧/归还缓冲边界，保留署名；去掉示例UI，加入本项目帧池和错误状态 |
| R08 | PipeWire 音频示例：https://github.com/PipeWire/pipewire/blob/4287f31510771fc999f8a58a024c81ca10b8d55f/src/examples/audio-capture.c | 可复制MIT采集示例的流生命周期；双音源、时钟/重采样/混音由录制服务承接 |
| R09 | PipeWire源适配：https://github.com/PipeWire/pipewire/blob/4287f31510771fc999f8a58a024c81ca10b8d55f/src/gst/gstpipewiresrc.c | MIT文件，用于理解DMA-BUF、元数据、队列和格式；不因此引入完整GStreamer主线 |
| R10 | OBS Portal/PipeWire：https://github.com/obsproject/obs-studio/blob/0c790bd0151fb9f574867e025ecf57e6eedc58e2/plugins/linux-pipewire/screencast-portal.c 和 https://github.com/obsproject/obs-studio/blob/0c790bd0151fb9f574867e025ecf57e6eedc58e2/plugins/linux-pipewire/pipewire.c | GPL-2.0-or-later；参考成熟会话与GPU处理边界，实际复制必须保留许可，不将OBS整体嵌入 |
| R11 | FFmpeg 9.0.2：https://github.com/FFmpeg/FFmpeg/tree/946fcce07b6dcd0331c8cc609192aeff5e1924f8；mux示例：https://github.com/FFmpeg/FFmpeg/blob/946fcce07b6dcd0331c8cc609192aeff5e1924f8/doc/examples/mux.c | 直接依赖固定libavcodec/libavformat/libavutil/libswscale/libswresample；示例中流时间/排空流程可按文件许可复用；许可按实际configure/编码器确认 |
| R12 | gifski现有版本：https://github.com/ImageOptim/gifski/tree/1060eab4500a20f27e2fa3ab7e85473d0e921cbd | 继续固定1.34.0、AGPL-3.0-or-later，CPU帧供给与平台捕获解耦；不随意换成质量/内存不同的GIF实现 |
| R13 | LocalSend官方core：https://github.com/localsend/localsend/tree/44f48f18a5503c43873570ff489d27ff1983e198/packages/core；协议：https://github.com/localsend/protocol/blob/62bd3406ec80d62f2ed46269cdc06c4dcc391083/README.md | 固定v1.19.0/core和公开v2.2协议，Apache-2.0；项目薄C ABI、五类受控补丁与原生测试见#4 |
| R14 | vokoscreenNG：https://github.com/vkohaupt/vokoscreenNG | 参考Qt录屏状态、音源和桌面交互，不整体搬运UI或并行维护另一套录屏架构；采用具体文件前补固定SHA/许可 |
| R15 | 部署：https://github.com/linuxdeploy/linuxdeploy 和 https://github.com/linuxdeploy/linuxdeploy-plugin-qt | 使用成熟AppDir/Qt插件部署工具；P00固定工具commit/资产SHA，不下载浮动continuous后假装可复现 |
| R16 | 视觉参考：https://github.com/VoltAgent/awesome-design-md/blob/main/design-md/apple/DESIGN.md 和 https://github.com/VoltAgent/awesome-design-md/blob/main/design-md/apple/README.md | 采用中性色、单交互蓝、清晰层级；桌面密度以本项目docs/design.md为准，不照搬官网大标题/大卡片 |

优先使用 R07/R08 等许可清楚的官方边界代码和直接库依赖，减少自研协议/媒体轮子。GPL项目不能以“改名”规避许可；引用产品行为也不能表述为已复制源码。Qt/FFmpeg/gifski/LocalSend 的许可分别核对，根MIT声明不自动覆盖组合发行物。

## 5. 目标结构与依赖方向

```mermaid
flowchart TD
    A["app：装配、CLI、退出"] --> U["ui/qt：唯一界面"]
    A --> S["services：应用用例与任务"]
    U --> S
    U --> M["editor/capture/recording：会话与模型"]
    S --> M
    M --> C["core：标准库规则"]
    S --> C
    S --> P["platform：系统适配"]
    M --> P
    P --> W["Windows 原生后端"]
    P --> L["Linux X11 / Portal / PipeWire"]
    S --> T["transfer：LocalSend C ABI"]
```

图表示运行时调用方向；编译时平台实现由 app 装配，公共合同不包含 HWND、COM、PipeWire裸类型或具体 QWidget。不能为了得到一个句柄让 core 依赖 platform。

| 目标路径 | 责任 | 约束 |
| --- | --- | --- |
| src/core | 几何、像素检查、稳定编号、历史、命名、版本、拼接等纯规则 | 仅标准库，可独立编译测试 |
| src/editor、src/editor/shapes | EditorDocument、形状数据、命中/工具状态机和历史 | 不拥有QWidget/D2D画刷，不自己存档 |
| src/capture | CaptureSession、ScrollCaptureSession、预览/选区编排 | 平台采集/注入在适配层 |
| src/recording | RecordingSession、音视频队列、编码控制和完成结果 | 不依赖窗口可见性或UI定时器维持媒体时钟 |
| src/services | 配置、语言、QR、归档、导出、缩略图、更新、传输用例 | 每种业务一条实现；任务生命可长于窗口 |
| src/services/rendering | Qt离屏绘制、文字测量/完整合图、图像编码 | 可链接QtGui；不链接Widgets、不读全局窗口 |
| src/platform/qt | QStandardPaths、QClipboard、Qt网络/调度等共享适配 | Qt公共能力统一使用，Win/Linux特殊行为另分 |
| src/platform/windows | Win32/COM、GDI/DXGI/MF/WASAPI、热键、文件/回收站 | 资源RAII，同线程COM配对 |
| src/platform/linux | XCB/SHM/RandR、libportal/Qt6 parent、PipeWire、XDG | Qt私有头只允许在固定的parent适配target，不扩散 |
| src/platform/rust | 聚合bridge crate、自有C ABI和上游补丁 | Rust缓冲由Rust释放；无panic跨ABI |
| src/ui/qt | 全部窗口、画布、工具条、设置、历史、传输和提示 | 唯一UI主题/组件；仅展示状态和派发命令 |
| src/app | QApplication、CLI、服务装配、单实例、品牌和退出 | 唯一生产事件循环 |
| cmake、build、scripts | presets、依赖恢复、版本/资源生成、平台打包 | 源清单显式列举；生成物进入artifacts |
| tests、tests/qt、tests/windows、tests/linux、tests/transfer | 规则、UI、原生平台、协议与故障验证 | 产品EXE不内置测试入口 |
| docs | 设计理由、扩展约束、支持矩阵、失败语义和验证方法 | 全小写kebab-case；不重复抄API/常量清单 |

只在真实平台/资源接缝建立 CaptureBackend、RecordingSession、SystemClipboard、FileCommitter、DesktopIntegration、TransferAdapter 等合同，不引入通用服务定位器或多余插件总线。具体接口名称可在职责不变前提下调整。

### 5.1 当前代码迁移映射

| 当前代码 | 目标处理 | 关键回归 |
| --- | --- | --- |
| src/app/main.cpp、App.*、pch.h | Qt入口与装配；系统函数下沉平台；删除全局Ling PCH | F01、退出/单实例 |
| src/core/*.h | 原位保留，必要时补跨平台文本/路径适配 | 现有九组纯规则测试 |
| src/capture/WinCap.*、CutMask.* | CaptureSession + Qt CaptureWindow | F02、原图/屏幕坐标 |
| src/capture/CapLong.* | ScrollCaptureSession + 平台采集/滚轮接口 | F07、增量内存 |
| src/editor/WinPin.*、History.*、ShapeFactory.* | EditorDocument、Qt PinWindow/EditorCanvas、模型历史 | F03–F06、延迟销毁/票据 |
| src/editor/shapes/* | 保留九工具规则，移出Ling控件/D2D资源 | 全部选项、马赛克/橡皮语义 |
| src/ui/AnnotationPanel.*、AnnotationPanelLayout.h | Qt列表与共享文本编辑器；保留纯布局规则 | 输入焦点、完整文本 |
| src/ui/toolbars/* | Qt工具条；保留ToolbarMetrics，重写Ling相关ToolbarLayout | 44DIP命中、窄屏换行、不抢焦点 |
| src/ui/settings/*、WinClipboard.*、Tray.*、Tip.* | 唯一Qt设置/历史/托盘/提示 | 密度、分页、弹层、跨屏 |
| src/services/AnnotationRenderer.* | 独立Qt离屏合图；旧DWrite/D2D作为迁移对照 | F06；该文件当前并非跨平台 |
| src/services/ImageExport.*、MediaHistory.* | 图像导出/归档服务 + 系统适配 | F10/F11、原子提交/复制 |
| src/services/Setting.*、Lang.*、ImageRecognition.* | 脱离WinRT/Ling；保留数据/语言/quirc | F12/F13、编码和目录优先级 |
| src/services/Update.* | Qt Network任务 + 平台包选择/验证 | F14、旧版过渡 |
| src/recording/CapVideo.*、VideoMp4.* | 会话独立；Windows录制实现收拢平台目录 | F08、时钟/声音/停止 |
| src/recording/VideoGif.* | 通用GIF编码器 + 平台帧源 | F09、finish错误不能吞掉 |
| build/windows/*.vcxproj、slnx、Version.props | CMake接管；过渡对照完成后删除旧生产工程 | 干净构建、不依赖旧.deps |
| tests/windows/*及scripts/* | 保留场景，迁移Qt GUI harness、平台测试和脚本入口 | 不能只删除旧测试来变绿 |

## 6. 跨模块数据、线程与生命周期合同

### 6.1 像素和坐标

1. 区分原图像素、Qt逻辑DIP、显示器物理像素、Portal源逻辑尺寸、PipeWire实际帧像素；每个转换显式带ScreenId/SourceId、比例、裁剪和旋转。
2. 不对虚拟桌面整体乘一个DPR。混合缩放下逐屏转换；Qt逻辑桌面可能有间隙，按实际屏幕矩形处理，负坐标合法。
3. CPU图像明确宽/高/stride/top-down/BGRA/alpha/色彩空间；保留既有PixelBuffer溢出和预算校验。
4. GPU帧使用后端自有lease/handle，媒体快路径不强制转成QImage；编辑/截图路径按需生成CPU快照。媒体FrameLease另带像素格式、各plane的stride/offset/有效大小、源PTS与时钟域、色彩primaries/transfer/matrix/range及crop/rotation。编辑用单plane BGRA不代表所有录制帧；所有plane检查溢出/边界，并明确buffer/FD归还和关闭责任。
5. 借用缓冲不得跨越下一次捕获、队列归还或设备重建；异步消费必须持有lease或复制到有界帧池。
6. 屏幕SDR采集alpha为255；导入透明图保持原始alpha。QImage直通/预乘格式转换必须被测试，不能因GUI显示正常就假定导出无损。
7. HDR/10-bit输入必须正确转为声明的SDR或走已验证HDR路径；不能无标记截断后报告正常。首版保证8-bit SDR工作流，其他能力写入矩阵。

### 6.2 模型和文本

EditorDocument拥有原图、图形、活动历史、稳定批注ID和完整文本。UI只持ID/只读快照与临时交互状态；不建立另一份独立历史或批注事实。

跨平台新持久化/网络文本明确UTF-8；既有config.json与Lang按实际BOM兼容读取UTF-16LE/UTF-8。Windows wchar_t与Linux wchar_t宽度不同，不能把wstring内存直接当UTF-16或线缆数据。QString、UTF-8、原生文件路径的转换集中在边界，覆盖非BMP字符、中文路径和换行。

### 6.3 线程和任务

- QApplication/QWidget/QPixmap/系统剪贴板及UI变更在GUI线程。
- 编码、文件hash、视频封面、网络流和大图合成使用有界后台任务；QImage工作副本不可与UI并发修改。
- 每次任务带session/generation；回调使用Qt context/QPointer或明确弱生命周期，禁止裸this跨异步假设存活。
- Qt构建启用GLib dispatcher，Portal控制面在确定所有权的单个GMainContext中调度；不另开第二个GMainLoop争用同一context。PipeWire数据面使用独立loop。P00验证回调线程、取消和parent生命周期，并将同步阻塞接缝移出GUI线程。
- 关闭设置/历史/发送窗口只解除展示订阅；明确取消动作才取消对应可取消任务。
- 退出顺序：停止接受新命令→取消待决授权请求及发现/更新/传输→请求录制结束→停止采集生产并排空/关闭媒体→等待worker/回调停止→关闭窗口和平台资源。活动录制拥有的Portal session/FD由录制服务按停止顺序释放，不能被“取消全部授权”提前关闭；首次错误和已完成数据必须保留。
- 不能在GUI线程join一个正等待GUI回调的worker；同步点/超时/错误路径必须在设计中可解释。

### 6.4 真实结果与能力状态

捕获、编码finalize、归档、另存为、剪贴板、发送/接收分别返回结果，不能互相冒充成功。能力状态至少区分 Available、RequiresPermission、Unavailable、Busy；执行结果区分 Completed、Cancelled、Denied、Failed。启动探测和运行时设备变化都可更新能力。

## 7. 统一 UI / UX 与完整用户旅程

### 7.1 视觉和组件合同

沿用当前设计规范：https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/docs/design.md

| 区域 | 统一要求 |
| --- | --- |
| 设置 | 默认720×500 DIP、160侧栏、内容最大560、至少24横向留白；内容列居中，文字/表单内部稳定对齐 |
| 历史 | 默认760×560 DIP；32DIP常规操作、14DIP正文，紧凑列表；不把每条记录做成巨型卡片 |
| 字体 | 正文14DIP、辅助字按既有可读比例、标题分级；统一字体回退与行高。尊重系统可访问性设置，不靠缩字解决溢出 |
| 截图工具条 | 44×44DIP命中、24DIP图标；空间不足换行；不能因历史按钮要变小而全局缩小工具条 |
| 控件 | ThemeTokens + 统一QStyle/QProxyStyle/组件；按钮、开关、QComboBox弹层、菜单、焦点环和禁用态同一套规范 |
| 历史性能 | QAbstractItemModel + QListView/delegate或等价按需绘制；不为成千条记录永久创建完整控件树 |
| 缩略图 | 保留宽高比、不裁掉用户内容；视频用真实封面，无封面有占位；异步缓存可重建 |
| 辅助交互 | 图标有本地化Tooltip/可访问名称；Tab/Enter/Esc/方向键可操作；错误/禁用原因可见 |
| 动效 | 轻量且可关闭，不阻塞点击/截图；避免通过大位移动画改变窗口定位 |

Qt的同一主题保证视觉规则一致，允许系统文字栅格化差异。首版优先系统字体与可靠CJK回退；验收环境固定字体集。若需随包字体，仅引入有明确再分发许可的字体并登记体积/版本；不能直接附带Apple专属字体。

### 7.2 必需旅程

**US01 截图→批注→复制/保存**：F1/托盘/CLI→选择源和区域→编辑九工具/完整备注→生成最终图像→先提交归档→复制真实图像/另存为→历史出现记录。复制失败保留已归档文件和编辑内容，提示实际失败点。

**US02 录屏→历史**：选择区域/格式/音源→必要授权→准备成功后计时→选择保存/复制/明确丢弃。保存或复制先结束采集与编码→完整关闭文件→归档→另存/复制文件/历史封面；保存对话框取消不丢弃已完成归档。明确丢弃则停止并清理本会话临时结果，不进入历史；与错误后的可恢复文件分开处理。

**US03 双屏移动**：设置、历史、贴图和非全屏工具窗口走原生标题栏或QWindow::startSystemMove/startSystemResize；只初次定位或显式恢复时处理居中。刷新、语言切换、screenChanged/DPI事件不重新居中、不释放不属于自己的鼠标捕获。

**US04 历史→设备发送**：条目紧凑发送图标/菜单→设备选择→确认媒体→对方接受→进度→对方完成提交→成功。刷新设备不改变当前选择；关闭设备窗任务继续；显式取消才停止。

**US05 接收**：显示设备名、类型、大小和存储位置→接受/拒绝→临时接收→完整校验→本机时间命名并归档→历史出现。不会自动改写系统当前剪贴板。

**US06 更新/安装**：关于页下载适配当前OS/架构/安装形态的完整包→校验并保存Downloads→显示实际路径与后续操作。用户手动运行安装器或替换完整便携目录；不在下载完成后自动执行。

**US07 不可用/拒绝**：Portal拒绝、快捷键被占用、无音源/托盘、显示器移除都有独立状态和有效退出入口；不显示空图/零字节文件作为成功。

P02先产出真实Qt窗口截图/可交互样例和状态图供评审，设计文档引用对应窗口、组件或截图证据；不是再另建一套与正式Qt组件无关的HTML最终实现。

## 8. 平台适配细节

### 8.1 Windows

- 用现有GdiCapture作为截图基线，保留DC/bitmap缓冲复用；将屏幕枚举、窗口吸附、光标和捕获排除封装。
- DXGI/MF/WASAPI留在Windows后端；必要HWND只用于系统调用，由适配器获得，不传入纯模型。
- Qt管理Per-Monitor DPI和原生移动；QAbstractNativeEventFilter仅处理Qt公共API无法承担的热键/设备事件，不另做第二套窗口DPI定位循环。
- 全局F1用系统注册；录入快捷键时暂停本应用绑定，失败恢复原键。
- Known Folders、文件定位、CF_DIB/CF_DIBV5/PNG/CF_HDROP和回收站保留对应系统语义。
- DPI awareness在创建首个窗口前确定；不能在Qt已接管后再调用旧初始化逻辑覆盖。
- COM apartment与MF初始化/销毁逐线程和逐会话配对；测试捕获设备丢失、锁屏/恢复、跨GPU和无音频包。

### 8.2 Linux X11

- XCB + MIT-SHM为高频CPU捕获候选；共享内存不可用时使用明确回退，保证stride/边界/销毁。
- RandR读显示器布局/旋转/变化，XFixes光标，窗口信息与热键按X11规则实现。
- 自动滚动通过对应输入扩展并报告失败；不以root运行应用解决权限。
- 真X11会话与XWayland区别记录。不能用XWayland根窗口抓图冒充整个Wayland桌面。
- X11剪贴板是所有权协议，验证关闭窗口、后台驻留、退出后有无剪贴板管理器的实际粘贴结果。

### 8.3 Linux Wayland / Portal

优先 libportal + libportal-qt6；其Qt6 parent适配使用Qt私有头，必须与随包Qt6.12.1同源编译，限制在单独Linux target，并在依赖升级时单独回归。禁止混用系统Qt版本编译的parent桥。libportal 0.11.0要求GIO/GLib≥2.80，纳入Ubuntu24.04构建与运行依赖验证。

- 使用可失败返回的xdp_portal_initable_new(GError**)；初始化失败只影响依赖Portal的能力，历史/编辑仍可使用。避免xdp_portal_new()及内部调用它的XdpQt::globalPortalObject()便利路径在D-Bus不可用时终止进程。
- xdp_session_open_pipewire_remote()实际包含同步D-Bus调用，不能在GUI线程的Start完成回调里直接执行。优先用窄的异步上游补丁或QtDBus/GDBus调用补齐有限超时与取消；不能仅把不可取消同步调用塞进worker就宣称完整可取消。请求持有会话引用，失效generation/迟到FD必须安全关闭。

- 读取Screenshot/ScreenCast/GlobalShortcuts/RemoteDesktop接口版本与能力，按实际存在的字段调用。
- Screenshot返回授权图像后，在应用内完成编辑/裁剪。v3的AvailableTargets是能力位集合，单次target只选其中一个目标；先探测版本/能力再用。旧Portal继续系统选择后应用内裁剪，不能把interactive视为区域截图保证。
- libportal尚未暴露的Screenshot v3 target等选项通过小范围上游补丁/QtDBus扩展处理，不能为了一个字段重写全部会话。
- ScreenCast按CreateSession→SelectSources→Start→OpenPipeWireRemote管理；取消、拒绝、Session::Closed、热插拔、锁屏、restore token失效都可退出。
- v6存在pipewire-serial时使用PW_KEY_TARGET_OBJECT；旧接口使用授权FD内node ID。两者不能互换，更不能根据旧node ID重新连接任意全局PipeWire源。
- parent使用真实X11/xdg_foreign identifier；不可用时按规范传空串，不拼造wayland:。GlobalShortcuts bind接收parent_window字符串，不能假定公开XdpParent存在导出字符串API；由同一窄适配层取得真实标识并管理窗口寿命。
- Portal流逻辑尺寸不等于实际帧像素，使用协商得到的format/size/stride/crop/rotation转换。
- 截图URI只按受支持本地文档语义打开，校验图片与预算；不任意删除Portal拥有的文件。
- F1是默认申请意图，界面显示系统实际绑定；缺GlobalShortcuts时提供可复制的桌面快捷键命令和入口。
- 普通xdg-shell不提供任意全局窗口定位/置顶保证，使用原生交互式移动。桌面私有协议只能作为有独立支持标记的可选扩展。
- 放大镜、像素取色和方向键微调基于已授权图像支持。复制坐标区分源内像素与桌面绝对坐标；只有可信源位置元数据和已验证转换才提供绝对坐标。Wayland缺此能力时明确显示/复制源内坐标，不能把局部坐标或mapToGlobal()占位值冒充全局位置。

上述接缝的固定源码：

- Qt parent及全局构造：https://github.com/flatpak/libportal/blob/fc4d62cfe131e8494c82f597f92b2234d584c367/libportal/portal-qt6.cpp
- 构建与private_headers：https://github.com/flatpak/libportal/blob/fc4d62cfe131e8494c82f597f92b2234d584c367/libportal/meson.build
- 失败构造：https://github.com/flatpak/libportal/blob/fc4d62cfe131e8494c82f597f92b2234d584c367/libportal/portal.c
- ScreenCast/同步FD：https://github.com/flatpak/libportal/blob/fc4d62cfe131e8494c82f597f92b2234d584c367/libportal/remote.c
- 快捷键parent参数：https://github.com/flatpak/libportal/blob/fc4d62cfe131e8494c82f597f92b2234d584c367/libportal/globalshortcuts.h
- Qt GLib dispatcher：https://github.com/qt/qtbase/blob/5af1a37e31a869cd6eb8a73d82e2c71a450e6634/src/corelib/kernel/qeventdispatcher_glib.cpp

### 8.4 长截图、贴图和托盘的实际交付

| 能力 | Windows/X11 | Wayland |
| --- | --- | --- |
| 长截图 | 保留自动滚动与拼接语义 | 同一次授权ScreenCast会话+用户手动滚动必须形成可用闭环；自动滚动仅在RemoteDesktop/libei授权和实际能力可用时开放 |
| 捕获区域 | 对应桌面坐标 | 基于已授权源，不能越过授权边界取其他屏幕 |
| 窗口吸附 | 原生窗口枚举 | 只使用系统允许的源/窗口选择；无能力时不伪装全局吸附 |
| 贴图定位/置顶 | 系统提示并实测 | 拖动可用；任意定位/永久置顶按compositor能力显示，不定时拉回旧坐标 |
| 托盘 | 系统托盘 | QSystemTrayIcon探测；无托盘时保留可进入的窗口和desktop action，不能隐藏后无入口 |
| 登录自启 | 用户级注册表/桌面方式 | XDG autostart，仅管理本应用条目；AppImage引用持久外层路径，禁止记录临时挂载目录 |

这里的手动长截图是针对Wayland权限模型的明确交付流程，需要UI提示、停止/完成按钮和相同拼接结果。不能把未实现的自动滚动简单改名为“已完全一致”。

官方规范：

- https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Screenshot.html
- https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.ScreenCast.html
- https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.GlobalShortcuts.html
- https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.RemoteDesktop.html
- https://flatpak.github.io/xdg-desktop-portal/docs/window-identifiers.html
- https://doc.qt.io/qt-6/application-windows.html
- https://doc.qt.io/qt-6/qwindow.html
- https://doc.qt.io/qt-6/highdpi.html

## 9. 编辑器、完整导出与长图的实施要求

### 9.1 编辑文档和工具

保留现有核心规则，逐个迁移九工具；不要以形似的第三方画板替代其产品语义。工具产生命令，文档提交/撤销；窗口管理捕获和焦点，不拥有编号的第二份事实。

- 普通序号与范围批注独立；删除、取消、撤销、重做、新分支都不得复用批注ID或改变幸存颜色。
- 范围只命中边、徽章、八点控制柄；内部继续可嵌套绘制。
- 拖动中新框失去capture则丢弃未完成框；已有框停在最后有效几何。
- 备注栏单个共享编辑器，列表只显示摘要；结束新框后再给输入焦点，不在已有拖动过程中移动视图。
- 文本输入中的Ctrl+C/Delete/Undo不误操作整个截图或整形状。
- 马赛克从原图与之前活动图形构成的内容取样；橡皮从原图恢复，不能用透明清空代替。
- 不把每次mousemove都变成完整历史项/大图复制，保持当前命令粒度。

### 9.2 渲染与输出

- 预览：Qt自定义QWidget画布 + QPainter，按可见区域/脏区更新；缓存静态底图和文字布局，不重复解码。
- 最终输出：独立QtGui服务使用原图与完整文档，QTextLayout/实际字体测量，先生成完整版面再分配和绘制。
- 不调用窗口grab()作为正式导出，不依赖当前滚动位置、屏幕DPR或仅可见说明。
- 复用现有Annotation布局/预算规则；默认256MiB像素预算和16384边长等基线在集中配置/设备上限中约束，分配前检查乘法与实际输出尺寸。
- 完整输出可以扩高/扩列，不能缩小原图或截断全文；失败不覆盖此前有效导出，不销毁编辑状态。
- 正式PNG编码使用受控像素缓冲；验证预乘alpha往返、透明0像素、边缘、颜色空间及未修改区域，必要时将原图字节直接复制至最终结果的对应未修改区域。
- DWrite/D2D原导出器保留为迁移期间对照测试，不成为另一套长期生产UI。最终Qt渲染覆盖后删除无用途的旧渲染依赖。

### 9.3 长图内存和输入

共用ScrollStitch，不重写匹配阈值；当前条带/等待/重试/停止规则从基线测试固化。将采集帧、滚动输入、拼接和预览分离。累计结果按增量追加/分块存储，预览只处理需要显示的部分。最大高度/内存到限时停止并保留最后有效结果，不能丢整个长图。

## 10. 录屏、音频与媒体完成状态

### 10.1 统一会话

```mermaid
stateDiagram-v2
    [*] --> Preparing
    Preparing --> AwaitingPermission
    AwaitingPermission --> Recording
    Preparing --> Recording
    Preparing --> Failed
    Preparing --> Cancelled
    AwaitingPermission --> Cancelled
    AwaitingPermission --> Failed
    Recording --> Stopping: 保存、复制、丢弃或输入故障
    Stopping --> Cancelled: 尚无有效帧
    Stopping --> Discarded: 明确丢弃且清理完成
    Stopping --> Failed: 无法收尾或清理
    Stopping --> Finalizing: 保存或复制
    Finalizing --> Archiving
    Finalizing --> Failed
    Finalizing --> RecoverableFailure: 首次错误仍需报告
    Archiving --> Completed
    Archiving --> RecoverableFailure
    Completed --> [*]
    Cancelled --> [*]
    Discarded --> [*]
    Failed --> [*]
    RecoverableFailure --> [*]
```

录制工具条只展示会话状态。StopIntent明确Save/Copy/Discard，保留现有录制“丢弃”动作；丢弃只清理该会话拥有的临时文件，不触碰已有归档，清理失败也要报告。用户可见的“已保存”必须晚于编码结束和归档提交；“停止请求已发送”不能当作完成。保存首个实际错误及收尾附加错误，后续Finalize成功不能覆盖它；无有效帧时停止视为取消，部分可恢复文件不进入成功历史。所有终态完成资源清理，不在GUI线程等待长时间flush/join。现产品没有可见暂停/恢复，本期不从底层字段推导或新增该功能。

### 10.2 Windows 保留与必要修正

- 保留DXGI/D3D11→MF与WASAPI路径，捕获资源随尺寸变化重建，正常帧循环复用。
- 原生回调、COM、GPU资源由后端拥有；移除对Ling窗口/dispatcher/路径工具的依赖。
- 时钟统一为有明确单位的单调时间，显式转换MF的100ns和音频采样时间；不能直接使用system_clock::duration::count作为跨平台单位。
- 保留编码回退和区域对齐规则，测试不同输出/适配器、奇数尺寸、设备丢失。
- HDR注释不作为已验证证据；SDR转换/颜色范围与结果测试单列。
- gifski finish返回值必须进入结果状态，不能在deleter中吞掉编码失败后继续归档。

### 10.3 Linux 管线

- 视频：授权Portal/PipeWire或X11→有界FrameLease队列→转换/编码→MP4封装。
- 正确性先覆盖SHM/MemFd；DMA-BUF/EGL/VA-API/NVENC等按实机能力启用。DMA-BUF不是可直接当线性普通内存读取的地址。
- 处理格式/modifier、stride、crop、rotation、光标模式、损坏帧和动态尺寸。不能在格式变化时沿用旧尺寸读越界。
- 音频：系统输出monitor与麦克风分别采集→单调时间对齐→重采样→有界混音→AAC。ScreenCast画面权限不等于获得系统音频。
- 软件兜底明确采用libx264 + FFmpeg内置AAC，不依赖硬件编码器或外部ffmpeg命令。P00固定x264提交与完整FFmpeg配置，包含--enable-gpl/--enable-version3及对应源码、补丁和许可记录，不启用--enable-nonfree，不为基础AAC引入fdk。启用libx264后的产物不能继续标作LGPL-only。若该发行组合未通过许可/分发门槛，必须另选并验证明确可分发的软件H.264后才可交付，不能只保留VA-API。
- 选用HEVC/H.264和硬件编码必须显示实际能力，输出仍遵循既有格式/帧率合同。失败不能悄悄降成GIF或丢音轨。
- 默认四种音源组合分别验证静音、无数据包、设备拔出和重选；不能只验证麦克风。
- 使用复用PCM/视频缓冲、明确背压/丢帧规则和时间戳；来源仍有效且已取得第一张有效图像时，静止画面无新帧可依媒体时钟复用最近帧。第一帧等待有明确超时；Session::Closed、设备丢失、格式失败和断流必须进入停止/错误，不能无限复制旧帧伪装正常。补帧与丢帧均保留真实时间轴。
- 停止：停止生产→排空/终止输入→flush编码器→写容器尾→检查结果→关闭文件→归档；错误保留可恢复临时结果和原因。

FFmpeg不通过P00性能/分发门槛时，记录证据后整体评审GStreamer作为替代方案；不在同一产品里无明确责任地维护两套平行完整编码管线。GStreamer也不会消除所用编码器的许可/部署要求。

软件编码与复用依据：

- H.264：https://github.com/FFmpeg/FFmpeg/blob/946fcce07b6dcd0331c8cc609192aeff5e1924f8/libavcodec/libx264.c · https://www.videolan.org/developers/x264.html
- 内置AAC：https://github.com/FFmpeg/FFmpeg/blob/946fcce07b6dcd0331c8cc609192aeff5e1924f8/libavcodec/aacenc.c
- API示例：https://github.com/FFmpeg/FFmpeg/blob/946fcce07b6dcd0331c8cc609192aeff5e1924f8/doc/examples/mux.c · https://github.com/FFmpeg/FFmpeg/blob/946fcce07b6dcd0331c8cc609192aeff5e1924f8/doc/examples/vaapi_encode.c
- 实际组合许可：https://github.com/FFmpeg/FFmpeg/blob/946fcce07b6dcd0331c8cc609192aeff5e1924f8/LICENSE.md

## 11. 归档、配置、语言、二维码与桌面集成

### 11.1 归档与文件安全

- 媒体统一从MediaArchiveService导入，路径取实际DocumentsLocation/huhucapture；Windows Known Folder重定向和Linux XDG目录必须实测。
- 文件名使用完成归档时的本地时间和现有冲突后缀；接收的原始显示名只作元数据，不能直接用于拼接目标路径。
- 临时文件在目标文件系统上使用任务独有随机名、排他创建；完整写入/关闭并校验后无覆盖提交。FileCommitter明确完成与持久化语义：延续Windows既有write-through要求，Linux在承诺落盘后ACK的路径检查文件与目录同步及错误；不能仅凭close()把同步失败视为成功。
- QSaveFile用于配置“替换旧文件”合适，但不能直接当作媒体“绝不覆盖”的实现：其commit有替换语义。媒体需要FileCommitter独立实现。
- Windows使用现有排他/无覆盖提交模式；Linux可用renameat2(RENAME_NOREPLACE)，不支持时使用经测试的同目录link/unlink等方案。不能用exists→rename的竞态检查代替。
- 跨文件系统导入先流式复制到受控staging，再校验提交；失败不能删除唯一源录制。
- 枚举只接纳完整顶层、合法时间戳、非空、普通PNG/GIF/MP4；不跟随符号链接/reparse，不递归清空目录。
- 删除前重验受管身份。先回收站，无法回收则明确二次确认或保留文件，不静默永久删除。
- 发送中源文件持lease；清空历史显示忙项/跳过并保留，不能破坏流。
- 缩略图进入CacheLocation，按media identity/mtime/size失效；缓存损坏可重建，原件永不按缓存清理。

QSaveFile依据：https://doc.qt.io/qt-6/qsavefile.html 和 https://github.com/qt/qtbase/blob/v6.12.1/src/corelib/io/qsavefile.cpp

### 11.2 系统剪贴板和定位

Windows保持PNG + DIBV5 + DIB图片兼容与视频CF_HDROP。Linux使用QMimeData图像/PNG与文件URI，并在Nautilus/Dolphin、浏览器及实际聊天/办公应用验证。必要原生格式适配集中SystemClipboard，不写在历史按钮里。

Linux剪贴板需要活跃所有者；关闭历史窗口不撤销所属数据，应用退出后的行为按桌面剪贴板管理器实测和文档说明。Wayland写入还受用户交互/焦点约束，应在有效操作上下文复制；失败保留归档和重试入口，不能把持有QMimeData视为系统已接受成功。

Linux定位优先调用org.freedesktop.FileManager1.ShowItems并正确编码文件URI；不可用时打开实际父目录并说明未能选中文件，不拼接shell命令。规范：https://wiki.freedesktop.org/Specifications/file-manager-interface/

### 11.3 设置与语言

- Windows保持EXE旁已有config.json优先，其次原APPDATA/huhucapture；Linux默认XDG ConfigLocation，显式便携模式才使用可写外层目录。
- AppImage挂载只读目录不能成为配置或自启路径。
- 兼容旧JSON数据、语言和自定义快捷键；缺键补默认，未知字段保留；迁移备份、版本标记、重复启动幂等。
- 旧便携版迁入安装版不能假定新安装目录能找到旧EXE旁配置。优先使用已知旧路径；找不到时提供选择旧程序目录/config.json的导入入口，展示来源、备份后迁移，不扫描整盘、不假报迁移成功。分别验证AppData、旧EXE旁、两者并存及重复导入。
- Qt JSON替换WinRT JSON时，旧config.json和Lang文件都识别UTF-16LE BOM、UTF-8 BOM和无BOM UTF-8后解析；现有Setting经Ling::Util::saveFile写配置同样含UTF-16LE BOM，不能只兼容语言文件。新配置可规范UTF-8，但先备份、保留未知字段并幂等迁移，不将编码错误误判为首次启动后重置快捷键/语言。
- 保留既有Lang/运行资源大小写和语言文件名；“文档小写”不要求重命名运行时Lang目录。
- Windows保留既有Lang目录优先/回退、不合并语义；Linux包资源→用户资源的加载策略明确并验证，缺键用内置英语。
- 自启修改成功才保存成功状态；路径带空格/Unicode必须正确引用，卸载仅清理本应用登记项。

旧配置编码证据：https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/services/Setting.cpp · https://github.com/xland/Ling/blob/2ae45005b2863b004b4432bfe85d6e63d7ee44ca/src/Util.cpp

### 11.4 QR

quirc保持现有C源码与许可证，多码/镜像/ECC重试不丢失。Windows现有UTF-8后回退路径与Shift-JIS行为固化为测试；Linux没有CP_ACP，必须显式定义编码回退并展示无法解码结果，不能把乱码作为成功。必要字符转换依赖按复用优先纳入锁文件，不引入OCR。

## 12. LAN 集成与 #4 专题衔接

本章节确定统一Qt中的集成，详细协议、五类补丁、限额与故障语义继承既有Issue第6–10节：https://github.com/NAMEWTA/huhucapture/issues/4

### 12.1 运行与 UI

- 默认关闭；用户启用后才创建监听/发现/runtime。关闭后停止UDP/TCP和后台发现。
- 统一Qt设备选择、接收确认、进度/失败状态；媒体行增加32DIP以内紧凑图标，不加巨型按钮。
- 只发送完整归档文件，不重新编码、不扫描全部系统剪贴板、不广播文件名/预览/目录。
- 设备名不是可信身份；保持实际TLS证书/指纹约束，证书变化明确提示，不能默认InsecureSkipVerify。
- 多网卡、VPN、休眠恢复、IP变更、组播受限和与LocalSend同机端口冲突需要真实测试；保留手动地址入口。
- 网络隔离/防火墙阻止时给具体失败原因，不要求用户关闭整个防火墙。

### 12.2 官方 Rust core 接入门槛

五类必要适配均形成独立patch、源码定位和测试：

1. 限制metadata JSON/header/字段与等待队列。
2. 约束监听接口、路由和发现范围，未用的浏览器/反向分享能力不开放。
3. 发送流错误、取消、背压和事件终态可靠传递。
4. 接收实际长度/类型/哈希校验，并由本项目归档服务无覆盖提交。
5. 成功ACK晚于校验和落盘；失败不能把临时文件误记为历史。

官方core并非稳定C SDK。采用项目自有opaque handle + 明确释放函数 + 有界事件/数据通道；禁止C++异常或Rust panic跨ABI。关闭后不再触发业务回调。

当前gifski已使用Rust staticlib。P00必须验证统一Rust工具链、Cargo.lock/features、Qt CRT和符号；优先项目聚合bridge生成一个staticlib，避免直接把多个各带Rust运行时的静态产物随意链接。不引入Flutter/Dart运行时。以官方core固定Rust 1.97.1为初始工具链核验候选；实际Qt同一可执行程序必须同时完成gifski编码与LocalSend TLS传输、取消、错误和回收，两个独立演示程序分别成功不算通过。原+crt-static及/MT由匹配Qt的动态CRT策略替换。

Rust构建与ABI依据：https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/rust-toolchain.toml · https://github.com/ImageOptim/gifski/blob/1060eab4500a20f27e2fa3ab7e85473d0e921cbd/Cargo.toml · https://doc.rust-lang.org/reference/linkage.html#mixed-rust-and-foreign-codebases

### 12.3 文件与结果

发送持稳定读取lease；接收只写受控staging，检查接受的元数据、实际字节、哈希、媒体格式和磁盘预算后导入。部分接受/拒绝、断线、取消、校验失败、确认超时和归档失败分别显示。

沿用#4初始预算：控制JSON 1MiB、最多64文件元数据、默认2并发、块/队列总字节有上限、进度5–10Hz、传输额外内存初始64MiB。单条UI不免除服务端限额。实际预算集中TransferLimits并经测量校准，不散落常量。

P10a是首发硬门槛：完成huhucapture Windows↔Linux、Windows↔Windows、Linux↔Linux。P10b为独立附加里程碑：与固定LocalSend v1.19.0双向媒体互操作，分别记录字段、确认流程和不支持项；未通过前不宣传“完全兼容LocalSend”。本应用两端互传证据不能替代P10b；P10b未完成不阻塞其他基础门槛已通过的首发，也不扩大为任意格式/目录同步。

## 13. 构建、安装、更新与发布

### 13.1 唯一构建与依赖恢复

- 根CMakeLists.txt、CMakePresets.json；目标至少分core、models/services、qt_ui、platform_windows/platform_linux、app与tests。
- 显式源列表与target范围编译定义/链接，禁止全局include/lib将Windows依赖传到Linux或core。
- Windows采用匹配Qt的/MD Release、/MDd Debug；Rust和原生依赖同CRT策略，不跨边界混用不同allocator释放对象。
- Linux固定容器、Qt/Qt-private配套依赖、libportal/PipeWire客户端、FFmpeg构建参数；不捆绑宿主PipeWire daemon或GPU驱动。
- build/dependencies.lock.json扩展OS/arch/source SHA/哈希/patch/features/license/source archive字段；.deps只存恢复，artifacts只存生成。
- build/version.json为唯一版本输入；CMake生成版本头、Windows RC、Linux元数据、About和发行清单。releases/publish.json核对而不另维护独立值。
- PowerShell/shell脚本调用同一CMake/CTest/安装树，保留本地/CI一致性。生产源码不能依赖当前工作目录或开发机绝对路径。
- 直接使用Qt/CPack/linuxdeploy成熟部署能力，再补最小平台脚本；不自研通用安装/热更新引擎。

### 13.2 安装与资产矩阵

| 资产模板 | 用途与验收 |
| --- | --- |
| huhucapture-vX.Y.Z-windows-x64-setup.exe | Windows图形安装/升级/卸载；采用CPack/NSIS成熟安装器，默认用户级位置，安装应用所需Qt/运行库/许可 |
| huhucapture-vX.Y.Z-windows-x64.zip | 完整便携目录，包含exe、Qt DLL/plugins、运行库、语言、许可与元数据；不能只解压exe |
| huhucapture-vX.Y.Z-windows-x64-symbols.zip | 同次构建PDB及必要映射，故障定位用；不进入普通下载默认项 |
| huhucapture-vX.Y.Z-linux-amd64.deb | Ubuntu/Kubuntu安装、桌面入口与卸载；依赖和私有库布局从实际安装树生成验证 |
| huhucapture-vX.Y.Z-linux-amd64.AppImage | Linux便携入口；包含xcb/wayland插件和必要库；提供免FUSE解包运行说明 |
| huhucapture-vX.Y.Z-linux-amd64-debug.tar.zst | 同构建Linux调试符号/build-id，普通用户无需下载 |
| build-info-windows-x64.json、build-info-linux-amd64.json | 各平台源SHA、版本、编译器、依赖、CRT/ABI、构建参数与资产哈希 |
| release-manifest.json | 产品版本、平台/架构/包类型、资产名、大小、hash、最低系统和安装形态；由已验证产物生成 |
| SHA256SUMS.txt | 聚合所有实际资产的校验，不被单平台覆盖 |
| 对应依赖源码/补丁与许可材料 | 满足实际Qt/FFmpeg/gifski等组合发行义务，说明获取地址和可重建方式 |

Windows用windeployqt/Qt部署CMake API生成干净目录并审计依赖；Linux用linuxdeploy及Qt插件，显式验证Wayland插件、translations/imageformats和libportal-qt6来自匹配Qt。不能把开发机PATH中的DLL或系统Qt偶然加载成功当作包完整。

CPack/NSIS的默认模板并非用户级安装；P11采用受控的单一NSIS模板，显式RequestExecutionLevel user、LocalAppData安装目录、HKCU卸载/升级登记和current用户开始菜单，不能只改目录后保留HKLM/all-users行为。安装器/便携包的app-local CRT来自匹配工具链允许再分发的REDIST清单，不打包Debug CRT、不依赖开发机已安装VCRedist。P00先验证这条最小安装链。

Windows安装器、便携包、Linux包都必须处理：首次启动、重复安装、从旧版升级、运行中安装提示、路径带空格/中文、卸载、重新安装。**卸载默认保留Documents媒体与用户配置**；移除数据必须是独立明确选择，不能递归删用户文档目录。

Linux稳定app-id与desktop文件一致，建议io.github.NAMEWTA.huhucapture；图标、WM_CLASS/desktopFileName、Portal身份、托盘和自启使用同一身份。安装器与AppImage的路径/更新模式分别识别。

### 13.3 旧更新器到 Qt 完整包的过渡

已确认v0.0.5只接受固定huhucapture.exe、64MiB以内、PE版本匹配；Qt动态库版不能继续把裸程序作为这个资产发布。

实施顺序：

1. P11a在现有Windows分支/入口完成“支持完整包清单的下载器”桥接变更，保留旧EXE下载回退和完整目录/安装说明；这部分仍使用现有Windows构建与五项资产门槛，可以早于新Qt壳/新归档服务完成。
2. 桥接版通过原有Windows验证及下载验证后独立过渡发行；使用受控完整包fixture验证新下载契约，不等待Qt首发才允许桥接发布。具体版本选择实施时下一未占用版本，本Issue不创建版本。P11b才是新Qt双平台完整包交付。
3. Qt首发使用上述完整包，不发布缺依赖的同名单裸EXE，不将安装器伪装为原有可直接替换的应用EXE。
4. 桥接版只有仍是latest时能被旧版直接发现；Qt版成为latest后，跳过桥接的v0.0.5不会自动回溯历史Release。Release/README必须提供一步手动下载完整安装包/ZIP的路径，并明确旧内置下载链的边界。本计划采用“一次桥接 + 跳过桥接者手动安装”，不把旧EXE原样挂到新tag伪装兼容。
5. 完成切换后删除旧UI/旧构建，不长期维护两个产品；保留旧发行和回退资料。

### 13.4 新版下载任务

- 根据OS/arch/packageKind选择稳定资产；已安装DEB不下载EXE/AppImage覆盖系统文件，便携ZIP用户不误拿裸exe。
- 下载到实际Downloads，流式写任务独有.part并计算hash；包大小按资产类别设预算，不沿用旧64MiB上限或一次性整包进内存。
- 验证仓库/发行tag/清单schema/资产名/声明大小/hash与平台版本信息，拒绝路径穿越、错误架构、伪装包和缺失依赖清单。
- 同名排他提交，失败仅清理本任务临时文件；不覆盖用户已有下载。
- 完成后只显示路径、打开文件夹和安装/替换说明，不自动执行/重启。
- 关闭页面不取消服务任务；退出应用取消未完成下载并正确释放网络对象。
- 首个Qt/Linux包尚未成为latest时，用受控HTTP提供本次实际包验证，再在发布后做latest烟测；不能要求尚未发布的资产先被真实latest下载成功。

### 13.5 CI 与发布顺序

新Qt生产线使用一个workflow编排Windows/Linux构建和最终聚合发布；所有平台检出同一SHA。PR只验证和上传artifact；Qt稳定发布只能在双平台完整必需门槛通过后运行。一个发布作业验证完整资产→创建/核对tag与draft→上传→校验→公开latest，不能两端各自抢创建同名Release。

唯一过渡例外为P11a：旧架构Windows桥接版本沿用现有Windows生产门槛和资产集合，不宣称Qt/Linux已经交付，不受尚未完成的双平台Qt发行门槛阻塞。桥接完成后不长期维护第二条旧UI产品线。

保留Actions固定SHA、最小权限、显式release声明、拒绝移动已有tag、源SHA/version/asset一致性和失败日志。依赖/编译参数变化至少完成Windows Debug/Release和Linux对应配置。发布不从另一个提交重新构建混入符号或运行包。

官方部署：

- https://doc.qt.io/qt-6/windows-deployment.html
- https://doc.qt.io/qt-6/qt-deploy-runtime-dependencies.html
- https://cmake.org/cmake/help/latest/cpack_gen/nsis.html
- https://github.com/Kitware/CMake/blob/v4.4.3/Modules/Internal/CPack/NSIS.template.in
- https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files?view=msvc-170
- https://cmake.org/cmake/help/latest/cpack_gen/deb.html
- https://github.com/linuxdeploy/linuxdeploy-plugin-qt

## 14. 工作分解、依赖与 PR 交付

每个工作包由一个责任人认领；并行任务共享第3节合同和第6节接口，不能各自另造保存、时钟、状态或目录服务。允许在单一重构分支/隔离工作树短期推进，最终生产只保留统一架构。

| ID | 优先级/责任 | 前置 | 工作与产物 | 完成门槛 |
| --- | --- | --- | --- | --- |
| P00 | P0 架构/验证负责人 | 无 | 固定v0.0.5证据；F01–F15映射；支持范围、Qt/CRT/libportal/FFmpeg/Rust/许可原型；记录性能基线 | 关键原型可运行，缺口有明确决定；不能只提交技术选型文档 |
| P01 | P0 构建负责人 | P00 | CMake/presets/版本源/资源/固定依赖/最小Qt壳/CI双平台骨架 | 干净检出可构建两端，核心测试无需Qt |
| P02 | P0 UI负责人 | P01 | ThemeTokens、控件、设置/历史/设备/错误状态样例，Qt跨屏移动原型 | 真实UI截图/交互证据，字体/弹层/密度一致，混合DPI拖动通过 |
| P03 | P0 模型负责人 | P00；集成依赖P01 | EditorDocument、形状/历史/会话、像素/坐标/能力/结果合同 | 现有九组核心测试通过；模型不依赖UI/平台头 |
| P04 | P0 Windows负责人 | P01/P03 | Windows截图、窗口/光标、热键、COM、DXGI/MF/WASAPI等适配 | 无Ling窗口也可调用；资源/线程/失败状态明确 |
| P05 | P0 Linux负责人 | P01/P03 | X11、libportal/Qt parent、PipeWire帧、全局键、桌面/文件能力 | 真X11、GNOME/Plasma Wayland能力逐项可验证 |
| P06 | P0 服务负责人 | P01/P03 | 配置/语言/QR、归档/无覆盖/回收/剪贴板、缩略图、文件lease | 旧数据兼容；失败/取消/并发不丢原件 |
| P07 | P0 产品UI/编辑器负责人 | P02/P03/P04/P06；Linux联调P05 | P07a正式QApplication/CLI/单实例/托盘、完整设置/历史/关于/QR；P07b截图画布、多贴图、九工具、共享批注和完整导出 | F01–F06、F11–F13实际用户旅程；样例不能代替正式窗口 |
| P08 | P0 采集负责人 | P03/P04/P05/P07 | 长截图会话与Qt预览；Wayland手动滚动/可用授权输入 | F07，增量内存/停止保留结果 |
| P09 | P0 媒体负责人 | P03/P04/P05/P06；UI集成P02/P07a | Qt录制工具条、Windows保留后端、Linux音频/FFmpeg、共享GIF | F08/F09，保存/复制/丢弃、音源四组合、finalize、长时同步和回收 |
| P10 | P0 传输负责人 | P00/P03/P06；UI集成P02/P07a | Rust core/C ABI、发现/确认/进度/取消、归档导入与设备UI | P10a：F15与#4五类patch/故障/双端互传；P10b官方互操作独立附加 |
| P11 | P0 分发负责人 | P11a仅P00/现有Windows入口；P11b依赖P01/P06/P07a | P11a旧Windows更新桥接；P11b完整包更新器、Windows安装/ZIP、LinuxDEB/AppImage、manifest | F14与干净机器安装/升级/卸载；桥接和Qt首发分别按第13节门槛 |
| P12 | P0 集成/验证负责人 | P07–P11必需部分；不含附加P10b | 全平台功能、物理输入/IME/DPI、录制/LAN、性能与包验证 | 第15节证据齐全；未测试不得标通过 |
| P13 | P0 架构/构建负责人 | P12 | 移除Ling/Yoga/旧事件循环/旧生产工程/过渡代码，更新规范 | 删除后干净检出重新构建验证，无生产旧依赖 |
| P14 | P0 文档/发行负责人 | P13 | 文档、upstream/许可证、支持矩阵、完整README、发行声明/说明 | 同SHA双平台全部门槛通过后才进入正式发布 |

```mermaid
flowchart TD
    P0["P00 合同与原型"] --> P1["P01 构建基础"]
    P0 --> P3["P03 模型"]
    P1 --> P2["P02 Qt组件与窗口"]
    P1 --> P4["P04 Windows"]
    P1 --> P5["P05 Linux"]
    P3 --> P4
    P3 --> P5
    P3 --> P6["P06 通用服务"]
    P2 --> P7["P07 编辑器"]
    P4 --> P7
    P6 --> P7
    P7 --> P8["P08 长图"]
    P5 --> P8
    P4 --> P9["P09 媒体"]
    P5 --> P9
    P6 --> P9
    P6 --> P10["P10 LAN"]
    P2 --> P10
    P6 --> P11["P11 安装与更新"]
    P8 --> P12["P12 集成验收"]
    P9 --> P12
    P10 --> P12
    P11 --> P12
    P12 --> P13["P13 清除旧架构"]
    P13 --> P14["P14 文档与发布"]
```

图为新Qt主线主要依赖，P11a旧版桥接可从P00独立推进，完整前置以表格为准。Linux、Windows、通用服务可在合同冻结后并行；编辑器/媒体/LAN仍需共同集成，不能凭各自库测试完成标记整个产品已完成。

### 14.1 可认领任务清单

- [ ] P00-1 固定源SHA、旧发行包、输入样本、功能/命令行矩阵和基准机器。
- [ ] P00-2 Qt6.12.1 + MSVC/CRT + 现有原生后端 + gifski可链接运行。
- [ ] P00-3 Linux Qt + libportal-qt6 + Screenshot/ScreenCast/GlobalShortcuts取消与parent生命周期原型。
- [ ] P00-4 Linux MP4系统声/麦克风 + 软件编码兜底、许可和分发原型。
- [ ] P00-5 LocalSend核心C ABI、受控补丁、Rust聚合库；同一Qt进程同时验证GIF与真实TLS传输。
- [ ] P01 双平台CMake、唯一版本、固定恢复、最小壳和核心测试。
- [ ] P02 设置/历史/设备界面样例、统一字体/弹层、原生跨屏拖动。
- [ ] P03 图形/历史/状态/像素/坐标/结果模型与现有回归。
- [ ] P04 Windows能力从Ling解耦，保持原生媒体路径。
- [ ] P05 Linux X11/Wayland完整能力与权限/设备状态。
- [ ] P06 配置/语言/QR/归档/复制/回收/缩略图/lease。
- [ ] P07a 正式CLI/单实例/托盘、自启、设置/历史/关于/QR与全部菜单/键盘流程。
- [ ] P07b 九工具、多贴图、共享批注、完整导出。
- [ ] P08 长截图和Wayland实际滚动流程。
- [ ] P09 双平台MP4/GIF、音源组合、保存/复制/丢弃、finalize/恢复。
- [ ] P10a LAN发现、发送接收、错误与huhucapture双平台互传（首发门槛）。
- [ ] P10b 与官方LocalSend双向媒体互操作（独立附加里程碑，不冒充已通过）。
- [ ] P11a 旧版更新器桥接独立Windows验证/过渡发行，以及跳过桥接者手动迁移说明。
- [ ] P11b Windows安装/便携、LinuxDEB/AppImage、完整包更新与Qt双平台发行验证。
- [ ] P12-1 规则/Qt/平台/协议故障验证。
- [ ] P12-2 真实双屏、IME、GPU/音频和Linux桌面验收。
- [ ] P12-3 性能对照、长时资源和干净机器安装/升级/卸载。
- [ ] P13 删除旧生产架构并从干净检出重新全验。
- [ ] P14 更新文档、来源、许可证、资产说明和同源发行声明。

### 14.2 每个 PR 的评审材料

问题/目标与F编号、实际改动边界、复用URL/版本/许可、数据与线程所有权、对应失败路径、实际命令/结果、UI截图或录屏、未执行环境、后续依赖。纯搬目录PR和行为修复尽量分开；不把大量无关格式化混入平台迁移。

不以“能启动窗口”“CI通过核心测试”“可以下载artifact”代替产品完成。阶段PR只更新自己真正通过的复选框。

## 15. 验证、性能预算与发布门槛

### 15.1 分层验证

| 层级 | 必须证明 | 不能代替 |
| --- | --- | --- |
| C++核心 | 几何/编号/历史/命名/版本/像素/长图纯规则 | GUI、Portal、音频 |
| Qt服务/渲染 | 真QImage/QPainter/QTextLayout、完整导出、配置/文件错误 | 物理IME、系统剪贴板接收应用 |
| Qt GUI | 真窗口、鼠标/键盘事件、弹层/焦点、关闭后异步、历史操作 | 物理混合DPI和实际桌面协议 |
| Windows/Linux原生 | 剪贴板、回收、目录、授权、设备、录制后端 | 另一OS或另一Wayland compositor |
| 协议/文件故障 | 真TLS、文件系统、严格长度/hash、取消、磁盘故障、无覆盖和ACK顺序 | 只mock成功回调 |
| 实体设备 | 双屏/负坐标/不同DPI、IME、GPU、系统声+麦克风、热插拔 | Xvfb/offscreen单屏 |
| 完整包 | 无开发环境安装/运行/更新/卸载，依赖/ABI/符号匹配 | 开发目录运行或裸exe启动 |

### 15.2 必测场景

A01：100/125/150/200%以及100%+150%双屏，副屏在左/上、旋转、显示器移除；设置/历史/贴图连续移动不中断/回弹。

A02：九工具每种选项、普通编号与批注编号独立，嵌套/边框命中、撤销分支、焦点/capture丢失；中文IME候选窗、多行/emoji/长URL、45条批注和透明源图。对照基线快捷键/鼠标行为表验证贴图Ctrl+滚轮、右键工具条、双击复制和文本输入时快捷键归属。

A03：完整合图失败/超预算不覆盖旧结果；未改区域逐像素/alpha保持，字体区域以完整排版与可读性验收。

A04：真实截图/录制权限接受、拒绝、取消、session关闭、restore token失效；Portal不可用、旧版本字段、源失效不挂死。

A05：长图静止/到底/快速滚动、最大高度与内存限额、停止后保存/复制；Wayland手动滚动实际可用。

A06：MP4无声/系统/麦克风/双源，GIF无声；保存/复制/丢弃/清理失败、立即停止、100次启停、无音频包/拔设备、硬件不可用软件回退；30分钟音画同步、6分钟GIF和120分钟MP4上限。

A07：图片/文件粘贴到真实目标程序，含Wayland后台触发/失焦/复制后立即关窗；归档后原件可找回；回收取消/部分失败、不可写Documents、中文路径、同秒并发命名、符号链接/外部删除。

A08：LAN双向、多网卡/端口冲突/组播禁用、证书变化、拒绝/取消/断线/错误hash/超长和短正文/磁盘满/发送中清空历史。固定官方LocalSend互操作单列A08b/P10b附加证据，不与首发huhucapture双端门槛混算。

A09：真实旧UTF-16LE BOM配置夹具、坏JSON、未知字段、UTF-16语言、英语回退、便携路径、默认键迁移、自启动失败不假成功、无托盘可进入应用。

A10：旧版→桥接→Qt完整包；未升级桥接的手动路径；最新/同版本下载、错误OS/arch/hash、缺资产、重名、Downloads重定向、关页面/退出。

A11：Windows用户级安装/ZIP、LinuxDEB/AppImage（含免FUSE），干净环境首次运行/升级/卸载/重装，保留用户媒体/配置；包依赖与GLIBC实际要求检查。

A12：删除Ling/Yoga后干净恢复，无旧.deps也可构建/测试；应用import/ELF依赖、符号build-id、版本资源/品牌、许可/来源一致。

### 15.3 性能预算（目标，不是已有测量结论）

先固定机器、GPU、显示器、音源、输入集、电源模式、编译配置及冷/热启动口径。P00记录Windows v0.0.5基线，Linux与同硬件Windows分别列数据；系统授权的人为等待单独统计。

| 场景 | 初始验收预算/记录 |
| --- | --- |
| Windows截图/编辑/导出 | 同场景p95耗时目标不比基线回退超过10%；若超限提供profile和修正，不能直接降低要求 |
| UI普通操作 | p95目标100ms内；大图/hash/视频解码不占GUI线程；输入期间无长时间冻结 |
| 常驻与启动 | 记录总RSS/峰值/线程/句柄、冷启动/F1热唤起；Qt库固定开销单列，不伪造“仍与2MiB旧裸EXE相同” |
| 视频 | 1080p30默认链稳定；30分钟记录实际帧数/丢帧/CPU/GPU/RSS/音画漂移/停止耗时；4K30和1080p60为压力/能力项，不改默认值 |
| 长图/批注 | 1/10/50条批注与逐步增长长图记录耗时/内存；避免累计图反复全拷 |
| LAN | 固定1GiB样本与LocalSend1.19.0对比，初始稳态吞吐目标≥80%；hash准备与端到端耗时分别记录 |
| 有界流 | 传输额外RSS初始64MiB预算，不能随文件总大小线性增长；帧队列按字节/数量双限额 |
| 资源回收 | 100次开启/取消/关闭/重连后，句柄/fd/线程/临时文件无持续增长；检查稳定值与峰值 |

P00必须在固定测试机与输入下，先确定音画偏差、长时漂移、停止完成耗时和丢帧的可判定阈值；P09/P12按冻结阈值验收，不得测完后无说明地放宽。

4K BGRA一帧约31.6MiB、30FPS一次全帧遍历约949MiB/s只是尺寸计算。实现必须避免逐帧多次复制、经UI桥绕行或无界队列；不能把该计算写成性能实测结果。

如果系统能力阻止某项等价，更新支持矩阵和用户流程，并明确报告；不能凭“平台限制”取消本应可实现的基本功能，也不能把未测试标记为已支持。

## 16. 最终删除旧架构、文档与风险收口

### 16.1 Ling/Yoga 删除条件

在P12通过后移除生产Ling include/API/dispatcher、全局Ling PCH、Ling/Yoga工程与链接、LingRoot恢复路径、相关lock项、旧GUI harness依赖、旧MSBuild生产源清单和无用途兼容UI。

当前Yoga来自锁定Ling checkout，并非独立源码锁项，需一起清理恢复/打包规则。保留仍被继承代码要求的许可证和作者归属；docs/upstream.md中提到Ling是有效历史，不能以“整个仓库Ling字符串为零”验收。

不删除旧tag/Release、不改写git作者/历史、不借迁移清空贡献来源。检查范围是生产代码/构建/链接依赖。删除后重新从干净检出构建所有正式资产和测试，删除前的artifact不计。

### 16.2 文档交付

| 文件 | 必须记录的工程知识 |
| --- | --- |
| AGENTS.md、CONTRIBUTING.md | 新唯一技术栈/构建入口、所有权、核心与平台边界、真实验证约束 |
| docs/architecture.md | 唯一Qt展示层、会话/任务/平台依赖、线程和退出 |
| docs/conventions.md | CMake登记、Qt/C++对象边界、编码/路径/资源命名、异步规则 |
| docs/design.md | 字体/控件/密度、弹层/焦点/DPI、真实Qt组件和视觉证据引用 |
| docs/annotations.md | Qt文字测量与完整导出、像素/alpha、预算与失败保留 |
| docs/media-history.md | Windows/XDG目录、无覆盖提交、回收、租约/接收导入 |
| docs/updates.md | 完整包下载、旧版桥接/手动迁移、包管理器边界 |
| docs/building.md | 固定依赖、CRT/ABI、两平台安装树、各类产物用途、同源发布 |
| docs/validation.md | 测试分层、物理设备矩阵、性能口径、证据/未测试边界 |
| docs/languages.md、docs/brand.md | 语言格式/回退、字体与资源加载、统一huhucapture品牌 |
| docs/platform-support.md（新增） | 已验证OS/桌面/权限/能力、已知限制与实际替代操作 |
| docs/lan-transfer.md（新增） | 协议/身份/确认/租约/错误/提交顺序；链接代码和#4 |
| docs/upstream.md、third_party/NOTICE.md | 固定URL/版本/许可/实际复用类型和修改；致谢真实upstream |
| docs/readme.md、README.md、CHANGELOG.md、releases/<tag>.md | 文档地图、使用/安装/升级、每个产物作用、真实发行变化 |

维护文档统一小写docs/与kebab-case；标准根文件及上游LICENSE原名保留。写设计理由、约束、目录职责、扩展与失败语义，代码可快速查得的API/常量用链接，不再次维护重复表。计划与实际实现分开，不能将待验证条目写成“已通过”。

### 16.3 关键风险与停止条件

| 风险 | 必须采取的措施/停止条件 |
| --- | --- |
| Qt/CRT/Rust不匹配 | P00先验证/锁定；不能用忽略链接警告或不同CRT跨分配释放通过 |
| libportal-qt6私有Qt依赖 | 与Qt同源构建、隔离target、升级必测；若不兼容先修薄适配/上游补丁，不私下退成两套Qt |
| Wayland全局能力缺失 | 按能力矩阵提供授权/手动流程；不能承诺所有桌面任意定位/自动注入 |
| 编辑器仅外观相似 | F04–F06行为和真实导出门槛；原图/完整备注未通过不得切换 |
| 媒体时钟/停止/错误吞掉 | 单调单位、明确状态、真实音画/错误测试；零帧或损坏文件不入历史 |
| Qt发行体积和旧更新器 | 完整包/桥接/手动迁移，实际包预算；禁止缺运行库裸EXE |
| 外部代码许可与来源 | P00确认组合发行，精确文件来源、对应源码/补丁；不能声明所有组件MIT |
| 多条线重复业务 | 共享合同和负责人，归档/剪贴板/时钟/更新/传输各一处实现 |
| UI/性能退步 | 同机证据和profile；不能降低默认帧率/质量或隐藏功能通过 |
| 大重构长时间不可交付 | 小PR与阶段门槛；旧版作为对照/回退，最终一个生产目标 |

## 17. 总完成定义

- [ ] F01–F15在声明支持范围内都有实现、负责人和对应A项证据；附加P10b/A08b状态独立记录。
- [ ] Windows/Linux运行的是同一套Qt UI与业务规则，旧Ling/Yoga生产依赖已移除。
- [ ] 现有Windows截图/编辑/音频/录屏/归档/更新没有未说明的行为回退。
- [ ] X11、GNOME Wayland、Plasma Wayland有真实运行证据和准确能力矩阵。
- [ ] Windows↔Linux媒体互传闭环、故障语义和无覆盖落盘通过。
- [ ] Windows安装/便携和LinuxDEB/AppImage在干净环境可安装、使用、升级、卸载。
- [ ] 双屏混合DPI拖动、中文IME、完整批注、透明像素、MP4/GIF/四音源都有实际验证。
- [ ] 更新器下载完整正确包，旧版过渡可执行，用户媒体和配置被保留。
- [ ] 性能/资源预算有真实对照数据，所有未测边界明确列出。
- [ ] 全部依赖与复制内容有精确URL/版本/许可、对应源码和upstream归属。
- [ ] docs/、README、构建/资产/版本/发布声明与最终实现一致。
- [ ] 删除旧架构后重新全验，双平台同SHA资产聚合发布；本Plan本身不触发发布。

### 补充官方依据

- Qt窗口移动/高DPI：https://doc.qt.io/qt-6/qwindow.html · https://doc.qt.io/qt-6/highdpi.html
- Qt图像/文字：https://doc.qt.io/qt-6/qimage.html · https://doc.qt.io/qt-6/qtextlayout.html
- Qt系统集成：https://doc.qt.io/qt-6/qclipboard.html · https://doc.qt.io/qt-6/qstandardpaths.html · https://doc.qt.io/qt-6/qsystemtrayicon.html
- Qt QScreenCapture局限：https://doc.qt.io/qt-6/qscreencapture.html
- PipeWire DMA-BUF：https://docs.pipewire.org/devel/page_dma_buf.html
- 自启动规范：https://specifications.freedesktop.org/autostart/latest/
- Qt许可：https://www.qt.io/development/open-source-lgpl-obligations
- FFmpeg许可：https://ffmpeg.org/legal.html
- Rust跨语言静态库：https://doc.rust-lang.org/reference/linkage.html#mixed-rust-and-foreign-codebases
- 当前构建锁：https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/build/dependencies.lock.json
- 当前发布脚本：https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/scripts/publish-release.ps1
- 当前upstream归属：https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/docs/upstream.md


## 原始讨论

### @NAMEWTA · 2026-11-25T04:55:30Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7153287506
- 更新 · 2026-11-25T04:55:30Z

### 实施进度：共享模型与关键依赖验证已落地，继续保持未完成状态

代码在 Draft PR #6，当前验证提交为 `47b543b698d47c664d33f6431485bb1abcb9872e`。严格采用本 Issue 为主计划，没有以 #4 替代 Qt 主线。

已完成的具体改动包括：九工具模型及 EditorDocument 的原产品复用、Qt 完整批注合图、配置原字节备份与并发 / 别名保护、跨平台无覆盖文件提交、Windows 音频 / finalize 错误修复、固定 LocalSend core 补丁及 libportal 源码构建与控制面。

实际验证：

- [Qt / 共享组件](https://github.com/NAMEWTA/huhucapture/actions/runs/45549332986)：无 Qt 核心 18 项；Windows / Linux 各自 Debug 23/23、Release 23/23。
- [LocalSend --locked](https://github.com/NAMEWTA/huhucapture/actions/runs/45549333077)：Linux 189 项、Windows 188 项通过，包括真实 TLS、流错误、提前完成握手、发现上限与停止；两端 Cargo.lock 逐字节一致。
- [原 Windows 产品](https://github.com/NAMEWTA/huhucapture/actions/runs/45549333038)：Release / Debug、核心、WARP、smoke、GUI / 剪贴板、真实更新下载、打包通过；发布步骤跳过。

CI 曾发现并已修复两项真实缺陷：小文件提前 receipt 可能被误 ACK；Windows offscreen Box 字体引擎使中文字形检查假阳性。原失败断言保留，新增可靠回归。

**上述均不等于 P00、P03、P06、P10 或 P12 整包验收通过。** 正式 Qt 产品、PipeWire 帧、完整 Linux 编码、聚合 Rust / C ABI、LAN UI / 两台机器互传、完整安装 / 更新链仍在实施。真实 IME / 双屏 / 音源组合、GNOME / Plasma 授权、长时性能与干净机器验收未执行。

独立源码审查还发现 Qt Wayland 父窗导出的同步 roundtrip，以及 GIO session bus 断开时默认退出的问题；当前保持 P00 未通过并继续修复。实施与文档边界见 [docs/qt-migration.md](https://github.com/NAMEWTA/huhucapture/blob/47b543b698d47c664d33f6431485bb1abcb9872e/docs/qt-migration.md)。P12 之前保留旧生产回归入口，P13 / P14 门槛未到，因此不合并 main、不发布正式 Qt 版本、不关闭本 Issue。

### @NAMEWTA · 2026-11-25T06:38:48Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7155009654
- 更新 · 2026-11-25T10:37:56Z

实施进度更新（2026-11-25），以本 Issue 为唯一 P00–P14 主计划，关联 Draft PR #6。开发分支已推进至 e23d0bf66854e2e8b67f23b8c8b4a92dc67066a6；main 和正式 v0.0.5 未改变。

## 已取得的实际证据

- [6d2283f Qt 工作流](https://github.com/NAMEWTA/huhucapture/actions/runs/45591913477)：Windows Debug / Release 各 49/49 CTest 通过，包含共享截图界面、窗口激活、实际系统快捷键与自启、原生文件/MF 边界及录屏会话。Linux Debug 52/53 通过，唯一失败为真实 XTEST 热键激活；本次修复后仍须复验，不能据此宣称 Linux 全套通过。
- [6d2283f Native 双平台](https://github.com/NAMEWTA/huhucapture/actions/runs/45591913394)全部成功，包含单一 Rust 聚合库、真实 Qt ABI / TLS / 文件系统、应用持有的 LAN 控制器、持久身份、网卡配置、接收归档与共享设备/确认/进度界面。这些本机进程和 loopback 证据不代替双实体设备验收。
- [31c10c9 视频工作流](https://github.com/NAMEWTA/huhucapture/actions/runs/45586466483)在 Windows / Linux 的 Debug / Release 完成同批 MP4 / HEVC 检查；Windows HEVC 封面已使用共用固定 FFmpeg 解码补齐系统能力差异。
- [51eabbf 视频工作流](https://github.com/NAMEWTA/huhucapture/actions/runs/45588774226)的普通视频与 HEVC 检查继续通过，但新增 Windows 真桌面录制探针失败：一次归档提交 16 个输入 sample，实际完整解码为 21 帧。固定 FFmpeg 逐包逐帧证实输出是 30 FPS 时间轴，尚不能将其解释为丢帧或直接通过。新提交修复跨帧复用 MF sample/buffer 的真实所有权问题，并记录 Finalize 后原生统计；原严格计数断言仍保留，等待真实统计裁决。
- [51eabbf Qt 工作流](https://github.com/NAMEWTA/huhucapture/actions/runs/45588774217)的实际 Sway 父窗口/取消/销毁/超时/排空验证通过。Wayland PNG 与文件 URI 已有独立进程成功接收证据；文本检查因等待被 Qt 规范化的 MIME 名称而超时，完整 Wayland 流程尚未通过。
- 本地固定 Qt 6.12.1 与已校验的真实 Rust 静态库完成共享 GIF 编码、完整解码、文件归档、负 stride/帧 lease、真实写失败与身份替换检查。C++ ASan/UBSan 回归通过；Qt/Rust 二进制未重新插桩，LeakSanitizer 在 ptrace 环境未运行。录屏工具栏、截图/编辑器共享布局及 Portal 无总线/初始化取消/关闭准入测试也实际通过。它们均不替代真桌面、声音或物理交互。
- [6d2283f 旧 Windows 产品回归](https://github.com/NAMEWTA/huhucapture/actions/runs/45591913492)成功，继续作为 P12 前保留的生产回归基线。

## e23d0bf 新增集成与待复验修复

- 共用 GifEncoder 消费独占文件句柄和 FrameLease，复用固定 gifski，保留质量、16 FPS 与六分钟行为；Windows GIF 继续使用成熟 GDI，并接入与 MP4 相同的录制会话。新增真实 Windows GIF 桌面探针。
- 共用 Qt 录屏工具栏区分准备、计时、收尾、归档和输出确认，固定首个停止意图，保留恢复路径和重试；使用同一 44/24 DIP 组件与六份原语言。正式应用录屏装配仍在集成。
- Portal 正常退出等待真实初始化、请求、父窗及终态回调排空；关闭准入后不追加请求。允许真实无父窗 Screenshot，不伪造 Wayland 句柄。
- X11 映射重新查询在实际 grab 集未改变时保留合法键事件，修复首次 XTEST 设备映射可能吞掉热键的路径；新回归仍使用真实服务器输入。
- Wayland 文本测试按固定 Qt 的实际 MIME 规范化判断就绪，仍逐字节校验 UTF-8 与完整 Unicode 文本；失败时保留独立接收进程诊断。
- 开发 SDK 逐文件哈希/重定位曾通过，但后续实际运行暴露 XTEST 的 SONAME 链接缺失。本次从 runner 复制实际链接并在创建/恢复时检查每个 ELF 的真实 SONAME，不能把旧 SDK 清单通过误写为完整运行包通过。

本次实际 CI：[Qt](https://github.com/NAMEWTA/huhucapture/actions/runs/45596538507)、[Native/GIF](https://github.com/NAMEWTA/huhucapture/actions/runs/45596538478)、[Windows 基线](https://github.com/NAMEWTA/huhucapture/actions/runs/45596538716)、[视频/真录制](https://github.com/NAMEWTA/huhucapture/actions/runs/45596538455)、[SDK](https://github.com/NAMEWTA/huhucapture/actions/runs/45596530225)。这些新提交尚未记为 CI 通过。

正式 QApplication/截图服务装配、Linux 实际录屏与全音源、长截图、完整包更新安装仍在开发。实体混合 DPI/IME、GNOME/Plasma 授权、双实体设备互传、干净机器安装/升级/卸载和性能门槛尚未完成。P12 未完成前不执行 P13 清除旧生产基线，不合并 main、不递增正式版本、不发布、不关闭本 Issue。

### @NAMEWTA · 2026-11-25T10:33:40Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7159863766
- 更新 · 2026-11-25T15:58:55Z

## 中断恢复进度（检查点 6b7acf2，五条 CI 全部通过）

Issue #5 仍为唯一 P00–P14 主计划，#4补充Linux/LAN。成果保存在草稿[PR #7](https://github.com/NAMEWTA/huhucapture/pull/7)；#6独立工作保留并待合并前对账。main仍为 `0efaf45aae1062436da8238814bba17c325fe4d3`，正式版本仍为v0.0.5。

最新head `6b7acf2371df6ca228cd6537f605f68e88fc21d4`，实际PR merge `215d1a7c267f8d4b926a64db63b85903d950ed51`。**该提交五条workflow均completed/success**；下表全部是本轮真实结果。

### 最新同提交验证

| 范围 | 实际结果 |
| --- | --- |
| [完整应用/包/来源](https://github.com/NAMEWTA/huhucapture/actions/runs/45645209950) | fixtures、Linux、Windows、Windows-MP3→Linux四个job全部成功。Linux **79/79，39.28s**；Windows **70/70，85.25s**；安装树TLS、DEB/AppImage、NSIS/ZIP/符号包及来源收集上传均通过。 |
| [Qt/PipeWire](https://github.com/NAMEWTA/huhucapture/actions/runs/45645209968) | Windows Debug/Release各 **53/53**；Linux各 **59/59**。两配置真实Sway父窗/剪贴板和PipeWire capture、resize、daemon-loss通过，physicalDisplay/audioTested仍false。 |
| [Native](https://github.com/NAMEWTA/huhucapture/actions/runs/45645209986) | 双平台Rust实际TLS/文件系统及各 **4/4 Qt**，Linux14.13s、Windows23.72s。受控回环通过不替代物理双端，也未据此宣称历史偶发接收失败根因消除。 |
| [完整媒体](https://github.com/NAMEWTA/huhucapture/actions/runs/45645210062) | 两平台H264/HEVC Debug/Release各 **2/2**。另[本轮Windows原始MP3文件在Linux](https://github.com/NAMEWTA/huhucapture/actions/runs/45645209950/job/139329389327) **1/1，0.06s**，有效文件完整解码、晚期损坏拒绝。 |
| [旧Windows](https://github.com/NAMEWTA/huhucapture/actions/runs/45645210144) | 原生产构建/GUI/剪贴板/归档及真实v0.0.5下载通过；两项发布job实际skipped。41项WinRT transport通过，actualCompletePackagePassed仍false。 |

### 实际安装器流程已闭环

原始UTF8报告passed=true，5.4142s完成：首次安装/HKCU/当前用户快捷方式/标记；同目录重装保留无关文件与配置；拒绝更换目录且不阻塞/修改；旧复制卸载器隔离；当前卸载保留用户文件。最新控制台JSON全ASCII，解析后与保留中文路径的原文件完全一致，整Windows job正常退出。

Windows artifact15038893460，73,457,836B，SHA `afbd2a7b585cc7672160be01a2872f4b3fce18d00d5b28443652838f05ce9afb`，已下载并核验。实际portable ZIP30,151,770B、setup20,063,474B、symbols ZIP21,492,516B均流式核对manifest/build-info；setup SHA `0443f0e18abb8caa36c91fa7a563b001e7935fe77898f79f72dda3df8887cfb3`。包绑定215d、sourceDirty=false、developmentOnly=true；同目录重装不冒充跨版本或干净机器验收。

### 本轮修复与来源证据

已修复私有暂存句柄/owner与QSaveFile、首次/重复信任保存；MF冻结末帧区间及原错误保留；Windows路径别名夹具；固定NSIS完整分发根/Bin编译器和整参数/oname引用；固定Cargo1.97.1的registry比较规则及全锁原始来源准备。最后6b7acf2只修正报告stdout转义，已在真实Windows流程验证。

本轮Linux来源步骤与上传成功，CLI明确incomplete-bundle-retained、complete=false。源码tar120,633,744B，SHA `b6a858a710fa10f65cdd1059f78e5d07ae6d7b43ea689ba8e58799444c182d76`；GitHub来源artifact15038098895，192,814,500B。该轮核对日志与上传元数据，未重复下载大ZIP或补猜日志未打印的gap集合。

完整独立内容审核仍明确属于af704b3 / 实际11e261e7的artifact15036777781：502个ZIP文件、32,190个内层文件/链接、31,780个唯一组件文件、408份材料均与清单匹配；368份原crate锁SHA及实际registry vendor逐文件匹配，实际vendor369包/18,754文件，runtime23个源码文件与原tar一致。原report记录fetch/vendor/collector均exit0，缺100原crate补齐为0，源码和锁前后未变。

该已验清单complete=false、**40缺项**：13对应源码、14 vendor许可文本/明确绑定、8构建receipt、1runtime静态闭包receipt、2Cargo replay、1实际build identity、1最终部署来源映射。gifski上游LICENSE已归档，vendor绑定仍需补齐；比较策略不冒充replay。新head的两份来源脚本和三份依赖锁与此已验档案一致，但未将旧tar冒作新提交重新字节验证。

### 仍未满足的发布门槛

P11a真实完整新包正例和完整对应源码/构建部署证明仍未闭合。P12实体双屏/DPI/IME、GNOME/Plasma授权、音源组合/热插拔/长时同步、物理双端LAN、性能以及跨版本/干净机器安装仍未验收。保持Draft与旧生产基线，必要门槛及#6对账完成前不进入main、P13旧架构删除或P14正式发布。

### @NAMEWTA · 2026-11-25T12:24:27Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7162330947
- 更新 · 2026-11-25T12:24:27Z

实施继续集中在 Draft PR #6，最新已推送 c71d20f799adb3d5f569ea21a7f24d2681e6050a。

本批把 P08 长截图、P09 同源实时录制/音频、P11 完整包更新与安装树真正接入同一个 Qt 应用；同时拆开生产/测试 CMake，新增同 SHA 的 Windows/Linux 完整应用和开发包 CI。精确来源/许可证、原语言字节、受控文件提交与退出资源归还均随代码保存。

实际验证和边界详见 [PR #6 的本批证据](https://github.com/NAMEWTA/huhucapture/pull/6#issuecomment-7162320657)。完整应用本地链接、聚焦服务测试、无 IPC 生命周期、独立安装树和包内 TLS 已完成；本机 DEB 的真实系统 ABI 依赖审计失败，保留失败，完整原生 CI 尚在运行。

复核正在直接修复的缺口：录制控件/Wayland 首帧污染、原 toolPin 参数的编辑器恢复与持久化，以及 P11a 旧单 EXE 更新桥接。P08/P09/P11 仍处实施/验收中，不能把组件绿灯改记为 P12 完成。尚未达到安装/升级/卸载、硬件音视频、混合 DPI/IME、双机 LAN、性能稳定性和对应源码的正式发行门槛，因此未执行 P13 删除旧架构、main 合并、版本递增或正式发布。

### @NAMEWTA · 2026-11-25T13:08:18Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7163344512
- 更新 · 2026-11-25T13:08:18Z

已继续推送集成提交 `1f516bf5799551af1776839f56a21a16e652a4c1`（PR #6，97 个文件；远端树与本地冻结审查树逐字节一致）。本次仍属于 Issue #5 实施过程，未修改 main、正式版本或发布声明。

### 上一轮实际结果（c71d20f）
- 完整 Qt 应用及 `BUILD_TESTING=OFF` 生产配置在 Windows / Linux 均实际编译链接成功。GitHub PR 流水线实际检出合成提交 `864a2e2637704a7ad9f52577df9b88b330f19b7c`，其树与 c71d20f 完全相同；这不是合并到 main。
- Linux 实际生成 DEB、AppImage、调试符号和校验元数据；均明确标为开发产物，尚不能视为安装/升级验收。
- 全应用 CTest：Linux 85/86，Windows 73/76。独立视频检查流水线两平台通过；它没有覆盖全应用中新增的旧 MP3 录制兼容场景。
- 尚有真实失败：Linux 视频封面转换堆损坏、PipeWire 音源节点归属查询、Windows LAN 身份首次持久化、MP3 样本定位、滚动桌面画面就绪和运行目录探针的 SystemRoot 环境键；组件 Qt 验证另暴露 Windows 前台焦点和旧 headless compositor 协议不足。上述均保留失败记录。

### 本次修复与范围
- 复用加载中的 SettingsStore 保存编辑器 toolPin；录制控制条按实际采集验证排除/外置，隐藏前要求真正可用的停止入口。
- FFmpeg 封面使用官方对齐帧缓冲，真实 252×190 视频已复现旧代码越界并完成修复回归。
- LocalSend TLS 取消响应先完整发送，再有界半关闭/排空；没有把所有网络错误改判为取消。
- 旧 Windows 更新器接入共享完整包策略、流式下载和六语言交互，仍待本次真实 Windows 原生桥验收。
- 固定独立的 Sway/Portal 测试桌面及其必要源码版本；不把测试桌面添加为产品运行依赖。Windows 身份测试先增加不含私密信息的错误诊断，尚未改动生产 ACL。

本地新核心测试 29/29 通过，相关严格编译、真实媒体及 Qt 测试结果已保存。新双平台 CI 已启动：[完整应用/开发包](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326699)、[Qt/Portal](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326589)、[Rust 聚合](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326677)、[旧 Windows](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326937)。新结果尚未通过，不能用本地组件结果代替。

接下来继续修复旧 MP3 的“容器 sample 与 parser frame 不一一对应”生产检查，完成真实安装/同版本重装/卸载与数据保护验证，并推进 Wayland 隐藏控件后的新帧边界。物理双屏/混合 DPI、IME、GNOME/Plasma、实际双设备互传、长期运行、性能、跨版本升级及完整对应源码审核仍未验收；P12、P13、正式发布与关闭 Issue 的门槛不变。

### @NAMEWTA · 2026-11-25T13:33:14Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7163943885
- 更新 · 2026-11-25T13:33:14Z

继续按 Issue #5 的 P00–P14 计划推进，实施仍在 #6，未达到正式发布门槛。

已推送 adcf6972575c9c5d91380b13417a446d0761a7aa（25 个审查冻结文件）：
- 保留 FFmpeg 官方 demux/parser、时间戳和 skip/discard；MP3 增加与同一已打开文件的真实 MOV sample index 逐字节覆盖检查，修复 Windows 原生录制一个容器样本含多个音频帧时被误拒绝。只读原件对照得到相同 51 视频帧、80 音频帧、92,155 采样及 PCM hash；新增严格 decoder extent 补丁仍须新 CI 重新构建验证。
- Windows 文件定位测试等待真实 Explorer 目录呈现、唯一选中项、窗口关闭及 Shell 注销，再删除 fixture。前轮实际桌面 PNG 已证明已删除临时目录引发的 Explorer 对话框遮挡长截图；生产 FileRevealer 和逐像素验收标准未改。
- 修复 capture journey 失败展开时 translator/observer 的声明生命周期；为固定 Sway 1.11 测试桌面补齐真正需要的固定 libinput 1.26 公共头文件与构建。
- 接入真实 NSIS、ZIP、DEB、AppImage 的安装/同包重装或替换、原生选区交互、移除及配置/PNG/MP4/未知文件保留检查。独立 GUI probe 不进入产品，保留实际可执行文件、加载库、进程与桌面像素证据。接入不代表已执行通过；同版本重装不冒充跨版本升级。

前轮 1f516bf 的实际结果：
- [Native aggregate](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326677)：Windows/Linux 全部成功，包含真实 TLS 取消、256 轮即时 receiver cancel、退出时序和 Qt 控制层。
- [旧 Windows 回归](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326937)：成功；桥接 Debug 27 / Release 28 项、六语 About、实际最新稳定 EXE 下载通过。受控传输 fixture 不是完整 Qt 安装包升级，actualCompletePackageRun=false 仍保留。
- [固定视频样本](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326708)：Linux、Windows Debug / Release 均成功。
- [Qt 组件](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326589)：仍失败；Linux 在 Sway 编译缺 libinput.h，Windows Debug 63/66，已据实修复并待本次重跑。
- [完整应用](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326699)：两端完整编译已成功；Linux 应用与 PipeWire audio 步骤仍失败，Windows 测试/两端后续打包仍在运行，完成后继续读取原始证据定位。没有把组件成功记成全应用通过。

Wayland 新鲜像素、完整实际源材料、物理双屏/混合 DPI/IME、真实音源/双端 LAN、长时性能稳定性、干净机器跨版本升级，以及 P12/P13/P14 仍未通过。main、v0.0.5、Issue 开闭状态均保持；本提交不触发正式 Release。

### @NAMEWTA · 2026-11-25T14:00:19Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7164610408
- 更新 · 2026-11-25T14:00:19Z

实施继续在 Draft PR #6，新增提交 11c6033e51a26cd8dda5a403da239ccd5953fe72；完整修改和实际证据见 https://github.com/NAMEWTA/huhucapture/pull/6#issuecomment-7164603360 。

已修复实际 Portal MemFd 未映射、48 kHz 时间换算重复索引、私有身份新对象初始化、退出时媒体错误丢失和 NSIS 固定编译器定位，继续保留所有严格失败条件和数据保护。本批没有将未完成的 Wayland refresh/调用方一起提交。

adcf6972 的 Windows Qt Debug/Release 各 66 项、双平台聚合和严格视频、旧 Windows 回归通过；Linux Qt Debug 75 项通过后的真实首帧仍失败，已以实际日志定位修复，新 CI 45629021964/45629019826 重验中。物理双平台/IME/DPI/音源/真实双机、完整对应源码和安装升级门槛尚未满足。P12 未通过，P13 不提前删除旧基线，P14 不正式发布；本 Issue 保持开启。

### @NAMEWTA · 2026-11-25T14:48:03Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7165834376
- 更新 · 2026-11-25T14:48:03Z

继续按本 Issue 的 P00–P14 推进，关联 Draft PR #6 新增提交 `24f94d403acfe82212c955729e6e34de16bce5b4`。

本批落实同一授权 Wayland 来源的隐藏控件后刷新、真实首帧逐像素探针、录屏/长截图共享完成入口及 Portal/快捷键原生排空；同时修复两平台安装探针与 NSIS 失败/重试语义，接入固定 Qt/Rust/系统运行库的实际来源材料采集。完整源码与 notice 仍分开核验，未声称 source closure 完成。

已核实上一提交 11c6033：
- Qt：Windows Debug/Release 各 66 项，Linux 各 75 项，锁定 Sway/Portal/PipeWire 实际 MemFd 像素/resize/断开/归还均通过。运行：https://github.com/NAMEWTA/huhucapture/actions/runs/45629021964
- 完整应用 Linux 89 项与 6 种真实私有 PipeWire 音频图通过；4 个正向各 144000 样本帧，2 个真实丢失场景错误退出，全部 FD delta/cleanup errors 为零。物理音源和长时同步不在该验证范围。
- 完整应用安装链尚未通过：Linux 旧标题探针失败，Windows 探针名称与 WRL 冲突导致编译失败。本批已修复，等待新 CI，不把 Linux 组件/音频通过等同安装通过。运行：https://github.com/NAMEWTA/huhucapture/actions/runs/45629019826

本批当前只有明确记录的本地严格编译、负向与关闭集成验证通过；新增真实桌面/NSIS/材料采集要等待新 CI。下一项继续 GNOME 无托盘 desktop action 和工具链源码材料。

P12 的真实平台、混合 DPI/IME、物理录音/双机 LAN/长稳与性能等验收未完成；P13 删除旧架构及 P14 正式发布继续受门槛约束。不修改 main/正式版本，不关闭本 Issue。

### @NAMEWTA · 2026-11-25T15:51:55Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7167380628
- 更新 · 2026-11-25T15:51:55Z

继续按本 Issue 的 P00–P14 唯一计划实施，最新实现已进入 #6，提交 `659cc9d7f882e3fd1d92cdb6f2360ed2c31ab735`。

本轮完成共享停止入口接线（GNOME 已安装动作、原单实例 IPC、真实能力确认与六语提示）、原生回调后的 Wayland stream 析构、Windows MF 相邻实际采样区间、NSIS/原 Qt SPDX 校验修复，以及原生/Rust 工具链源码材料收集。已完成相应源码独立复审和受限本地验证；新的原生运行结果尚待 [完整应用/安装 CI](https://github.com/NAMEWTA/huhucapture/actions/runs/45649036685)、[Qt/Portal CI](https://github.com/NAMEWTA/huhucapture/actions/runs/45649036886) 与 [视频 CI](https://github.com/NAMEWTA/huhucapture/actions/runs/45649036728)。

上一提交 24f 的 [完整应用实际结果](https://github.com/NAMEWTA/huhucapture/actions/runs/45637885695)：
- Linux 93 项、Windows 79 项通过；双平台完整目标和 BUILD_TESTING=OFF 配置编译、运行时安装及真实 TLS 通过。
- Linux 六种实际 PipeWire 音频图通过；DEB 和 AppImage 实际产品拖选、像素、正常退出、同包重装、移除及原配置/PNG/MP4 保留通过。AppImage 是免 FUSE 路径，同包重装不是跨版本升级。
- Windows 原 H264/MP3 文件由 Linux 原字节完整解码通过。
- Windows 原 SPDX/NSIS 失败导致安装旅程未执行；Qt Linux 首刷新像素、独立 Windows Debug 录制尾槽仍有真实失败，已保留并进入修复重验。

P12 必要实体桌面、音源、双设备互传、长期性能、干净机器及跨版本升级未验收，完整对应源码也尚有缺口。因此 P13/P14 发布条件未满足，未切 main、未递增正式版、未关闭 Issue。文档的工作包状态和实际验证边界已同步更新。

### @NAMEWTA · 2026-11-25T16:55:00Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7168724509
- 更新 · 2026-11-25T16:55:00Z

实施进度已更新到 PR #6 的提交 [ba935844](https://github.com/NAMEWTA/huhucapture/commit/ba9358443207b9fa349de2bc0f47cebc0b13aa5c)。

上一轮 659cc9d7 实际通过：Linux 完整应用 97/97、Windows 79/80（空环境变量夹具失败）；两端生产构建/TLS、四种开发包生成；Linux DEB/AppImage 原生拖选、同包重装/移除、6/5 数据检查点及 16 个控制拒绝进程。真实 GIO 注册/监视/子进程 IPC、双端 Rust 聚合、Linux 六种 PipeWire 音频图与 Windows 旧 H264/MP3 文件的独立 Linux 解码完成。证据见[完整应用运行](https://github.com/NAMEWTA/huhucapture/actions/runs/45649036685)、[Qt 组件运行](https://github.com/NAMEWTA/huhucapture/actions/runs/45649036886)。

本批已落地：CMake 补装锁定 x264；Rust 原通知紧凑安装路径及完整来源映射；补充准确 Cargo 原许可；受控 Portal 当前缓冲移除后的既有重试调度；两处真实平台夹具修正；Windows 录屏原媒体/统计保留；Windows 源树差异与官方 SignTool 的有界诊断。具体复审、实际有限验证与全部失败项已在 PR #6 更新，文档同步到本次源码。

未通过项仍明确保留：Windows 安装生命周期、Release owner 销毁录屏尾帧、受控 resize/刷新、Qt SDK/FFmpeg/最终 payload 对应源码；新增代码需本轮 CI 裁决。P12 实体桌面、IME/DPI、两端局域网、音源/长期性能、干净机器与跨版本升级尚未验收。P13/P14 不越过依赖，Issue 保持 open；main/v0.0.5/发布声明不变。

### @NAMEWTA · 2026-11-25T17:37:51Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7169777697
- 更新 · 2026-11-25T17:37:51Z

## 实施检查点：ba935 原生 CI 与下一批未提交候选

当前已推送的开发 head 是 `ba9358443207b9fa349de2bc0f47cebc0b13aa5c`，PR #6 仍为 Draft。此轮实际 GitHub PR 合并提交是 `2d5f5349ece30002f7760eff0ef65ca39bf8ba33`，已核对其源码树与开发 head 相同（`5c4e581c720398a6ccea6960547dabd1c111aa5a`）；原包和媒体内的构建身份未改写。

### 已取得的实际结果

| 流水线 | 实际通过范围 | 当前失败或未运行范围 |
| --- | --- | --- |
| [完整 Qt 应用与包](https://github.com/NAMEWTA/huhucapture/actions/runs/45658905169) | Linux应用97/97；Windows应用80/80；两端关闭测试的生产配置及实际安装树TLS检查通过；两端开发包及符号生成 | Linux job成功；Windows job失败，见下文。独立legacy-mp3-linux job仍在运行，未计通过 |
| [Qt组件](https://github.com/NAMEWTA/huhucapture/actions/runs/45658905033) | Windows Debug 68/68、Release 68/68；Linux Debug 83/83；受控Portal实际capture、resize和daemon-loss及共享来源场景通过 | 独立Wayland刷新测试的刷新前PNG没有控件像素，未进入refresh；Linux后续Release未运行 |
| [原生视频](https://github.com/NAMEWTA/huhucapture/actions/runs/45658905038) | Linux Debug/Release通过；Windows Debug视频/HEVC以及保存、复制、丢弃录制通过 | Windows Debug graceful-shutdown的旧nearest-slot断言失败；owner及Release未执行 |
| [Rust原生聚合](https://github.com/NAMEWTA/huhucapture/actions/runs/45658905030) | Linux成功；Windows原Rust测试及Qt聚合4/5通过 | Windows接收UI首次可选文件断言失败，原日志不足以区分具体终态原因 |
| [原Windows产品基线](https://github.com/NAMEWTA/huhucapture/actions/runs/45658904988) | 原Release/Debug及既有回归成功 | 未发布，也不能替代Qt产品验收 |

Linux完整应用的六种真实隔离PipeWire音频图均完成：前四种各144,000样本帧，两个断开场景按合同返回错误；全部FD增量为0，明确是 `physicalDevices:false`。DEB与AppImage实际安装/同包重装、截图拖选、正常退出和移除成功，配置及原PNG/MP4保留。四次GUI运行所要求的16个控制请求拒绝路径已执行；这不等于活动录制的正向停止验收。跨版本升级未运行。

Linux CMake安装树现已包含固定原媒体前缀的x264。原生收集对libportal、PipeWire、x264、FFmpeg四个family均通过，实际25个安装路径得到原字节绑定，原worktree/index未变；仍明确没有完成可重现重建或全应用对应源码闭合。Qt379条部署路径已绑定；Rust vendor369个crate已保留，271项是metadata图计数，不是链接清单。Rust通知仍缺 `gif-dispose 5.0.1` 与 `rustls-platform-verifier-android 0.1.1` 的完整来源闭合。

### Windows仍需修复

- 官方Windows SDK SignTool对三个原Qt插件完成移除签名后的检查，但副本完整SHA1仍与原SPDX不同。严格SDK与Qt材料门槛继续失败，未改PE字段或放宽接受条件。
- FFmpeg原源码树与固定有序补丁后的树相差 **1条路径**；已由CI保存 `families/ffmpeg/source-differences.json`。尚未读到该条原始差异，不能猜测或宣称修复。
- 紧凑通知路径后的NSIS旅程已推进到已安装程序运行，但截图选区窗口检查未完成/排空，安装旅程仍失败。不能将包生成或文件安装当作完整安装验收。
- Windows原包artifact **15047286520**，API记录250,855,567字节、SHA256 `fb165adf5272e697b4b7243dd5331e4c79c15e0e3d8802f16827ddf0e2e79514`；尚未下载解包核对。Linux原包artifact **15047205519** 已实际下载并核对420,844,502字节、SHA256 `8948ed2d7162e5ce5c52d829405201479a7d73fbc8bf6a94ba90b13e22d1d8ab`，20,142个ZIP成员CRC通过。

### 下一批本地候选：尚未提交或推送

1. Wayland夹具先依次等待背景/控件实际exposed，再开始授权采集；原先至少1,000个可见控件像素和精确第一替代lease全像素检查不变。固定Qt严格编译链接通过，真实合成器复验未运行。
2. MF验证使用完整输入区间与最多一个部分尾区间定义输出覆盖，替换没有原生合同依据的nearest-slot假设；生产编码器未改。7份真实Windows原媒体已完整重解码通过，完整区间缺失/多出与统计错配仍拒绝。下一轮Windows全生命周期CI未运行。
3. 接收UI在原断言前保存真实事件、状态、选择项与时间，不修改生产动作、15秒协议超时或原断言。本地真实首传及后续协议场景运行后，完整测试因AF_NETLINK EPERM失败，未计全测通过。
4. 固定官方Qttools lrelease的实际46步构建已逐字节重现全部314个QM，与原SDK及两端实际产物相同。新增独立来源证据、原许可和输出目录预检；完整Git恢复/归档及Windows构建仍未执行。
5. 最终Linux AppDir材料候选重放官方linuxdeploy/patchelf/objcopy，精确绑定实际dpkg binary/source版本及APT原归档，并增加独立失败gate。当前只完成有限原输入验证和复审，完整原Ubuntu runner执行尚未运行。

本地执行环境随后变为 **unavailable**，执行服务返回 `exec-server transport disconnected / recovery timed out after 45s`。上述修改已在断开前写入，但完整下一批提交快照尚未合并核验；Qt翻译五文件仅有最后已核对SHA清单，尚未生成最终完整内容冻结JSON。没有在不可读工作区上推送或宣称这些候选已由CI验证。

恢复工作区后，优先读取Windows原artifact的FFmpeg差异、SignTool副本和安装GUI报告，核对候选原字节，再完成下一批审查/提交和原生CI。实体Windows/GNOME/Plasma、混合DPI/IME、真实音源与双端LAN、性能、长时运行、干净机器与跨版本升级等P12门槛仍未满足。

**main保持 `0efaf45aae1062436da8238814bba17c325fe4d3`；最新正式版仍为v0.0.5。没有合并main、递增版本、正式发布或关闭Issue #5/#4。**


### @NAMEWTA · 2026-11-26T08:37:11Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7186815185
- 更新 · 2026-11-26T08:37:11Z

## 2026-11-26：中断恢复、两个 Draft 的差异梳理与原生失败修复

本轮以 #5 为唯一实施计划、#4 为 Linux/LAN 补充，目标稳定版调整为 **v0.1.0**（完整迁移后的首个 minor release）。未改变 P12 → P13 → P14 门槛，也未把开发包标为发行包。

### 已提交（真实 Git 变更）

- [0ea9aaf](https://github.com/NAMEWTA/huhucapture/commit/0ea9aaf26154d5a046917f11216151de44ad5eb8)：从 #7 移植整数录屏尾区间规则及回归用例，保留 #6 实际采集结束时间；仅延长未提交的末样本至首个覆盖实际停止时间的合法 FPS 边界，完整解码/实际帧数/时间轴仍严格核对。增加 Wayland 全屏背景/控件原生曝光顺序与独立首帧验证；LAN 接收失败前补充有界事件诊断（未降低原断言，也未延长协议超时）。
- [bb416cb](https://github.com/NAMEWTA/huhucapture/commit/bb416cbea78f9eb9660bbb54db201a223cb433f0)：下载并核对 [原始 Windows CI 产物](https://github.com/NAMEWTA/huhucapture/actions/runs/45658905169/artifacts/15047286520)。安装 GUI 失败截图明确显示 `Physical desktop capture requires per-monitor-v2 DPI awareness`；增加显式 PerMonitorV2 应用 manifest，保留实际后端检查。源码差异报告中唯一 FFmpeg 文件 `tests/ref/fate/wavpack-cuesheet-tags` 的原工作树 blob 与固定预期 blob 完全相同（be6b694ae566a3bfd8f00410eb5b91764b53ac3d），强制 renormalize 才产生差异。改用从固定补丁 tree 初始化的独立索引进行普通 git add，仍要求 tree 完全相等、逐 blob 档案核验以及拒绝未知/ignored 文件；新增生产收集器回归测试。

### 证据及范围

- 本地对 0ea9aaf 的精确 RecordingTime.h 与测试（Git blob SHA 对照）使用 GCC + UBSan/Werror、Clang + Werror，均通过。
- 本地临时 Git 仓库复现 autocrlf=true：强制 renormalize 产生假差异，普通 add 保持预期 tree，实际内容修改仍产生差异。完整收集器新增测试、Windows 原生 manifest 与真实安装捕获仍由新 CI 复验，尚未报告通过。
- 最新 #6 head 为 bb416cb，已触发 [完整应用/打包](https://github.com/NAMEWTA/huhucapture/actions/runs/45784600408)、[Qt](https://github.com/NAMEWTA/huhucapture/actions/runs/45784600351)、[视频](https://github.com/NAMEWTA/huhucapture/actions/runs/45784600388)、[Native aggregate](https://github.com/NAMEWTA/huhucapture/actions/runs/45784600459)、[旧 Windows](https://github.com/NAMEWTA/huhucapture/actions/runs/45784600485)；目前尚无最终结果。

### 分支整合与门槛

两 Draft 在共同基线 6813367c 后独立实现，旧两个 head 的 tree 对比：31 个相同改动路径、253 个仅 #6 变更、84 个仅 #7 变更、136 个两边均变更且内容不等的路径（不等价于 136 个文本冲突）。采用 #6 作为整合基础，因为其最新验证覆盖了安装后真实截图、平台音频、源码材料等较广范围；#7 保留，逐项移植其独有实现、测试和证据，而非无条件覆盖/丢弃。#7 录屏尾区间规则已移植，其余尚未全量整合。

尚未解决或验证：Windows 3 个 Qt 插件与官方 SPDX 原始字节无法一致（签名去除后亦不一致）；Windows 安装/更新闭环和新 manifest 原生复验；Wayland 独立首帧实际像素；Windows LAN 接收 UI；P12 物理混合 DPI/IME/音频、GNOME/Plasma、双设备互传、固定基线性能/长时资源、干净机器升级卸载；完整 corresponding-source 归档；P13 删除 Ling/Yoga 后干净检出再验证及 P14 同 SHA 资产发布。

本轮没有将尚未完成的功能/验收标记为通过；未删除未整合分支，未合并 Draft、关闭 #4/#5 或创建 v0.1.0。主分支与当前稳定版 v0.0.5 保持不变。

### @NAMEWTA · 2026-11-26T11:56:16Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7191356341
- 更新 · 2026-11-26T11:56:16Z

重新打开主实施计划：P11a 桥接 PR #8 合并时，本 Issue 被关闭了；当时 PR 说明含有 GitHub 会识别的关闭关键字，即使它位于否定句中。已修正该说明，避免误导完成状态。

真实状态：仅旧 Windows v0.0.6 桥接已合入 main（37c98794c869174cab8c421d04f988a011d4139a），同 SHA 的 Windows 生产验证 run 45804645089 通过；发行 workflow 尚未执行，因此该版尚未发布。完整 Qt 集成仍在 Draft PR #6，P12/P13/P14 未完成，Issue #4/#5 继续保持开放。主实施计划正文与全部验收门槛保持原样。

正在修复 ca52ac77eccc53256f7fffa913aa514255d14dc2 的原生 CI 实际失败：Qt/ICU 上游 Git 换行转换影响原始字节检出，以及 Wayland 静止桌面恢复捕获的首帧。该提交 Windows Qt Debug/Release 各80项、两平台原生聚合与旧 Windows 桥接已通过。AppImage 静态依赖来源构建另在 validation/appimage-runtime-source 验证，暂未宣告成功。

## 附件链接

正文与评论中没有 GitHub 上传附件链接。
