# Issue #4 · [规划] Linux amd64 原生适配与 Windows/Linux 局域网剪切复制板互传

- GitHub · https://github.com/NAMEWTA/huhucapture/issues/4
- ID · `6595685419`
- 作者 · `@NAMEWTA`
- 状态 · `closed` / `completed`
- 创建 · 2026-11-25T02:21:04Z
- 更新 · 2026-11-29T07:47:07Z
- 抓取时间 UTC · 2026-12-01T07:21:09+00:00
- 完整讨论 · 11/11

## 原始正文

# Linux amd64 原生适配与局域网剪切复制板互传实施方案

> 调研日期：2026-11-25。源码基线：main `0efaf45aae1062436da8238814bba17c325fe4d3`，当前发行版 v0.0.5。本 Issue 是待实施的功能与架构计划；下文的指标、接口、目录与验收项不代表已经实现或测试通过。

## 1. 目标与关键决策

让 huhucapture 在现有 Windows x64 之外支持 Linux amd64（即 x86_64），并让同一可达局域网内的两台设备能够从本地“剪切复制板”选择截图、GIF 或 MP4，发送到指定设备，经接收方确认后进入其媒体历史。

Linux 适配可行，但 Ling 明确仅服务 Windows，现有 services/editor 也仍有 Windows 类型耦合。采用以下路线：

| 决策 | 选定方案与理由 |
| --- | --- |
| Windows | 保留 C++20、Ling、Win32、D2D/DWrite、DXGI/Media Foundation/WASAPI 原生路径，持续通过原有验证 |
| 共享层 | 复用现有 core、图形文档规则、媒体归档与传输会话；平台类型在适配边界内消化 |
| Linux UI | Qt 6 Widgets + QtDBus，沿用现有紧凑视觉与交互；Qt 只进入 Linux 目标 |
| Linux 采集 | X11 用 XCB/MIT-SHM/RandR/XFixes；Wayland 用 XDG Desktop Portal + PipeWire，按实际能力协商 |
| Linux 编码 | 直接调用成熟 FFmpeg 库及可用硬件编码；保留有界 CPU 回退，具体编码器/许可在 M0 锁定 |
| LAN 主方案 | 固定 LocalSend v1.19.0 官方 Rust core，经项目自有薄 C ABI 静态接入 C++ TransferService |
| 互操作协议 | 公开契约固定 LocalSend v2.2，HTTP 路径仍为 `/api/localsend/v2/`；显式限定实际开放路由 |
| 发布 | Windows 与 Linux 同一 SHA 构建、验证、聚合发布；版本仍由现有 Version.props 提供，避免双份版本常量 |

复用优先顺序：huhucapture 现有实现 → 已有依赖 → 官方可复用核心 → 成熟项目的适配模式 → 必要的薄适配代码。原生单进程边界继续保留；不为传输另起 Flutter/Dart/Node 或 LocalSend CLI 进程。

### 1.1 一致性的定义

一致性包括：相同的媒体与编辑数据、完整批注导出、归档规则、复制/保存/发送结果、失败保护、快捷键意图、控件密度和可测性能预算。Wayland 的系统授权、实际快捷键绑定和窗口定位由桌面环境参与决定，应在界面中准确呈现，不能用假成功或后台绕过权限来掩盖差异。

首批运行范围为 Windows 10/11 x64，以及明确验收过的 Linux X11、GNOME Wayland、Plasma Wayland x86_64 组合；不以一次 Xvfb 编译/启动结果宣称覆盖所有 Linux 桌面。

### 1.2 范围分级

- 发布硬门槛：Windows ↔ Linux 的 huhucapture 双向媒体发送、接收确认、完整归档、历史查看与再复制；Windows ↔ Windows、Linux ↔ Linux 同时回归。
- Linux 完整功能目标：截图、常用绘图/批注、二维码、媒体历史、PNG/GIF/MP4、录音、设置/语言/更新入口；长截图和贴图按后面的平台能力矩阵验收。
- 第一交付先完成单条发送；同一协议/服务支持多文件，批量选择作为后续明确子阶段。多设备同时群发不在首版范围。
- 附加互操作里程碑：与固定版本官方 LocalSend 桌面端双向交换受支持媒体，单独记录兼容范围。
- 本期不做自动监听/同步全部系统剪贴板、文本/密码同步、任意文件夹同步、云中继、账号体系、远程控制、浏览器反向分享、手机或 ARM64 客户端。

## 2. 当前代码事实与不能破坏的约束

| 当前代码/规则 | 已核实状态 | 本次对应工作 |
| --- | --- | --- |
| `src/core/` | 8 个仅标准库的头文件，含像素、批注、几何、历史、长图、媒体名、版本规则；顶层 9 个独立回归程序 | 两端共用并在 Linux 编译；不引入 Qt、WinRT、Rust 或网络头 |
| `src/services/MediaHistory.h` | 公共接口包含 HWND、BYTE、HBITMAP；目录、封面、复制、回收依赖 Windows | 抽取平台无关模型/归档编排，将系统操作留在适配层 |
| `AnnotationRenderer.h`、`ShapeBase.h` | 虽有独立布局规则，绘制仍暴露 D2D/DWrite/COM | 共用文档/几何/布局规则，分别实现文字测量与绘制 |
| `Setting`、`Lang`、`App` | WinRT JSON、Ling 资源/消息循环、Windows 自启/快捷键 | 分离纯数据、资源读取、持久化与平台装配 |
| `GdiCapture`、`VideoMp4`、`VideoGif` | Windows 缓冲复用、GPU/MF/WASAPI 及 GIF 编码路径 | 隔离为 Windows 后端；不强行逐帧复制到新通用 CPU 管线 |
| 录制默认值 | MP4 30 FPS、120 分钟上限，HEVC → H.264 可用性回退；GIF 默认 16 FPS、6 分钟上限，到时自动存盘停止 | Windows 行为保持；Linux 能力不足时明确实际编码能力，不静默改帧率/格式 |
| `WinClipboard.cpp` | 每页 20 项，封面按需后台加载、generation/弱生命周期；没有设备发现或发送会话 | 复用展示/生命周期模式，任务移交共享 TransferService |
| Rust 构建 | gifski 1.34.0 已走 Rust staticlib/C ABI，当前 Rust 1.88.0，Windows `/MT` | 为 LocalSend 扩展受控静态依赖构建，验证工具链/CRT/符号兼容 |
| 当前发行/更新 | 发布脚本严格白名单五项 Windows 资产；更新器固定 EXE/PE 校验和 64 MiB 上限 | 两平台聚合资产与更新选择必须同步改造 |

三种历史继续分开：编辑器 undo 历史、本地媒体归档、操作系统当前剪贴板。局域网发送基于已完成归档文件，不能重新抓屏或重新编码用户已经保存的结果。

既有媒体契约：系统 Documents/huhucapture；本地时间 `YYYYMMDD-HHMMSS` 与冲突后缀；只扫描顶层受管 PNG/GIF/MP4；原件不当缓存；完整提交后才入历史；清空仅回收受管文件，不递归删目录。六种语言文件保持 UTF-16 BOM，维护文档仍集中小写 `docs/`。

本次是显式跨平台扩展，因此需同步调整 AGENTS/架构/工程规范中仅适用于 Windows 的表述；保留原生单进程、所有权、线程、数据保护和来源归属约束，不另建第二套相互冲突的规范。

## 3. 用户故事与完整交互

### US-01：Windows 截图发送给 Linux

1. Windows 截图/批注并保存或复制，得到正式归档文件。
2. 在“剪切复制板”该条目的紧凑发送图标上点击，打开设备选择窗口。
3. 选择明确的在线设备，确认当前媒体；发送端显示“准备校验 → 等待对方接收”。
4. Linux 接收提示显示设备名、媒体类型、数量、总大小与本地接收位置；用户接受后才开始传正文。
5. 接收端完整校验并提交归档后，发送端显示成功；Linux 历史出现真实缩略图。
6. 用户在 Linux 点击复制/打开所在文件夹。接收本身不覆盖系统当前剪贴板。

### US-02：Linux 录屏发送给 Windows

录屏先完成停止采集、音视频编码与文件关闭，再归档并允许发送。发送原 MP4/GIF 字节；Windows 收到后生成本机封面，可预览、复制稳定文件引用或定位文件。不得把尚在写入的录屏文件送出。

### US-03：失败、取消与恢复

对方拒绝、设备离线、证书变化、网络断开、磁盘不足、校验失败、保存失败均显示不同的真实结果。关闭发送窗口只退订展示，显式取消才停止任务；退出应用取消未完成任务并回收工作线程，已完成媒体继续保留。重新启动后只显示已提交归档，未完成临时文件不冒充历史。

### UI/UX 要求

- 历史行沿用现有 32 DIP 控件高度、14 DIP 正文、封面比例和行密度。增加约 32×32 DIP 的发送图标或紧凑更多菜单，不再添加宽大的第三个文字按钮。
- 图标有本地化 Tooltip、可访问名称、键盘焦点和禁用原因；右键菜单提供同一发送动作。多选阶段使用明确选择模式，不永久加宽每一行。
- 设备窗使用当前 SettingsTheme 的背景、字号、圆角与间距；设备名、平台、可达状态居主层，地址/指纹放详情。发送对象预览固定在顶部，刷新不使卡片跳位或误选。
- 首次功能默认关闭；“设置 → 局域网互传”控制启用、设备名、接收提示。关闭后停止 UDP/TCP 监听与发现任务；点击发送可引导开启，不能隐藏在后台自行广播。
- 接收确认先展示元数据。原始内容在接受后发送；接收后的缩略图在本机生成。UDP 广播不包含媒体文件名、预览、目录或历史列表。
- 进度分别显示等待、传输、接收端校验/保存、完成；上传字节达到 100% 不能提前显示“已保存”。网络与磁盘状态不能仅靠系统通知呈现。
- 批量阶段支持部分接受/部分完成，已完成项不会因后续项失败而被回滚；结果列明成功、拒绝、失败、取消数量。
- 窄窗口、长译文、中文路径、100%/125%/150%/200% 缩放、双屏移动、键盘 Enter/Esc/Tab 必须验收。沿用现有设置与历史 UI，不移植 LocalSend 全部首页布局。

## 4. 共享结构与平台边界

以下名称是拟新增/重构的职责边界，不表示当前仓库已经有这些接口。

```mermaid
flowchart TD
    W["Windows Ling 界面"] --> S["共享 C++ 业务服务"]
    L["Linux Qt 界面"] --> S
    S --> C["标准库核心规则"]
    S --> P["平台能力接口"]
    P --> PW["Windows 原生适配"]
    P --> PL["Linux 桌面适配"]
    S --> T["LocalSend C ABI 适配"]
    T --> R["固定官方 Rust core"]
```

这是运行时协作图。公共头不得为了调用后端而包含其平台类型；适配器由各平台入口装配。

| 拟定职责/位置 | 责任与限制 |
| --- | --- |
| `src/core` | 像素/几何/历史/媒体名/版本/传输状态规则；只标准库 |
| `src/services`，必要时细分 `media/`、`transfer/` | 共享媒体归档编排、发送租约、接收提交、会话状态、能力模型；不拥有具体窗口 |
| `src/platform/windows` | 保留并逐步收拢 Windows 采集、编码、目录、剪贴板、回收、字体/图像、快捷键/自启实现 |
| `src/platform/linux` | X11/portal/PipeWire、Linux 编码、Qt 系统目录/剪贴板/文件/字体等适配 |
| `src/platform/network` | C++ LocalSendAdapter、协议事件与网络能力装配；不放 UI 或归档业务 |
| `src/platform/rust` | 自有聚合 bridge crate 与 ABI 头；统一 gifski/LocalSend Rust 依赖，生成一个 staticlib，控制导出与内存所有权 |
| `src/ui` 与新增 `src/ui/linux` | 现有 Windows 界面与 Linux Widgets；共用 ViewModel/命令/样式参数，分别做原生控件交互 |
| `src/app` | 各平台入口/装配，单实例动作分发；保留现有 CLI，Linux 增加明确截图/历史入口供桌面快捷键调用 |
| `tests/linux`、`tests/transfer` | 原生 Linux/协议与双机测试；顶层纯 C++ 测试继续独立 |

只在真实平台接缝引入接口：CaptureBackend、RecordingSession、图像/文字渲染、SystemClipboard、PlatformPaths/文件提交与回收、快捷键/自启、UiDispatcher。不要为每个类增加无意义的虚接口，也不要在服务/点击处理函数里重复实现目录、命名或协议。

### 数据与生命周期

- 共享模型及网络字段使用明确 UTF-8 契约。Windows `wstring` 与 Linux `wstring` 单元宽度不同，不能强转；UTF-16 BOM 语言文件由加载适配层显式解码。配置/语言 schema 一份，两端解析实现受同一组夹具约束。
- CPU 截图/编辑边界保持受校验的 top-down BGRA、尺寸/stride/alpha/借用寿命。录屏后端允许保留原生 GPU 帧，不能为了统一模型让所有帧都先复制成 `vector<BGRA>`。
- 图形与批注文档、稳定编号、完整备注、undo/redo、命中与裁剪规则共用；Windows DirectWrite/D2D 与 Linux Qt 文字测量/绘制分别适配。验收完整内容、布局边界与原图像素，不要求两套字体栅格逐像素相等。
- 设置/语言/UI 状态归 UI 线程；后台只收复制数据与任务令牌。事件先进入服务队列再派发到本端 UI，旧页面销毁后不得被回调访问。
- 传输/录制服务拥有线程与任务。退出顺序为停止新任务/监听 → cancel → 等待完成/回收 → 销毁服务和 UI；不可持锁调用可能同步触发回调的取消函数。
- 新生产源显式登记到对应目标与 Windows filters；公共服务不包含 Windows PCH。对禁止依赖做构建级检查，避免靠散落的 `#ifdef` 拼出两套业务。

## 5. Linux 适配方案与能力矩阵

### 5.1 界面与桌面基线

选择 Qt 6 Widgets、Gui、DBus 及必要 SVG/Wayland client 模块，先用 QPainter 完成静态截图与批注；不为了界面引入 Qt WebEngine、整个 KDE Frameworks 或 Windows Qt 目标。Qt/FFmpeg/PipeWire 的具体 patch 版本和构建参数在 M0 固定，禁止浮动 latest。

首个可复现构建/验收基线建议 Ubuntu 24.04 x86_64 + GCC 13/C++20；首批验收覆盖 Ubuntu GNOME Wayland、Plasma 6 Wayland 和实际 X11 会话。打包明确最低 glibc：若使用当前官方 Qt Linux 预编译包，则以其 glibc 2.39 边界验收，不能宣称兼容更旧发行版；如需更低基线，应在更老构建根中从源码构建依赖并重新验收，而非简单换 AppImage 后缀。

| 能力 | Linux X11 | Linux Wayland |
| --- | --- | --- |
| 全屏/区域截图 | XCB + MIT-SHM，RandR 几何；截图后本应用框选 | Screenshot portal；支持时使用其 Screen/Window/Area/Active Window 能力；得到授权图像后在本应用编辑 |
| 连续录屏 | XCB/SHM 或实测可用的 portal 后端 | ScreenCast portal → PipeWire；仅访问已授权源 |
| 多屏/缩放 | 每屏几何、DPR、旋转与负坐标转换 | 分别处理合成器逻辑坐标、流尺寸、物理帧像素与裁剪/旋转；不能套一个全局 DPR |
| F1 默认动作 | 原生全局键注册，报告占用冲突 | GlobalShortcuts portal 申请 F1，显示实际绑定；不可用时提供桌面快捷键配置入口 |
| 编辑、批注、二维码 | 共享规则 + Qt 渲染 + quirc | 同左，在已取得图像上工作 |
| 长截图 | 共用 ScrollStitch；用户滚动和受控自动滚动分开验收 | 首先保证授权采集+用户手动滚动拼接；自动输入需另行 RemoteDesktop/libei 授权与能力，不冒充普通截图权限 |
| 贴图/窗口移动 | 交给窗口管理器进行系统拖动 | 使用 startSystemMove；置顶/定位按合成器能力，不能定时 setPosition 拉回旧屏幕 |
| 图片/文件复制 | PNG/image MIME；GIF/MP4 文件 URI | 使用正常 Qt clipboard offer；验收文件管理器/应用粘贴与所有权生命周期 |
| 托盘与启动 | 有托盘则使用，提供 desktop entry | 探测托盘能力；无托盘时保留可进入的窗口/桌面入口，不把程序隐藏到无入口状态 |
| 目录与回收 | QStandardPaths + 系统回收站 | 同左；Documents/Downloads 遵循 XDG/用户重定向 |

Linux 登录自启使用用户级 XDG autostart desktop entry，只管理本应用条目。Exec/TryExec 指向持久入口；AppImage 识别外层文件路径，不能记录临时 `/tmp/.mount_*`。文件移动/删除导致自启失效时提示修复，无托盘环境仍保留可进入的窗口。

### 5.2 Portal 正确用法

- 读取各接口 `version` 与可用能力。当前官方文档的 Screenshot v3 增加目标能力，ScreenCast v6 增加更稳妥的流身份；实际系统可能仍提供旧版本，必须按探测结果使用可选字段。Ubuntu 24.04 等旧 portal 组合不能假设存在 v3 target；使用旧版允许的 Screenshot 请求，系统可能提供交互式选择，随后由应用对授权图像框选/裁剪。
- Screenshot 的 URI 严格按本地文档/文件语义解析；校验尺寸与格式。不能因为取得 URI 就任意删除其指向文件，必须明确 portal 与本应用临时文件的所有权。
- ScreenCast 会话按 CreateSession → SelectSources → Start → OpenPipeWireRemote，处理授权拒绝/取消、Session::Closed、锁屏、热插拔、恢复 token 失效。优先使用存在的 `pipewire-serial`，旧接口再使用 node ID，生命周期仍与会话绑定。
- `parent_window` 使用真实 X11 XID 或 xdg_foreign handle；没有 handle 时按规范传空串，不复制空 `wayland:` workaround。
- 不把 XWayland 当作可随意抓取整个 Wayland 桌面的 X11。Portal 不可用时清楚列出缺失能力，不能用黑屏或空图作为成功结果。
- Wayland 长截图在一次用户授权的 ScreenCast 会话中持续取得所选源帧，用户手动滚动时共用拼接规则；不逐帧发起 Screenshot。明确采集源、裁剪范围和本应用浮层遮挡策略；停止/取消/权限撤销即关闭会话与帧队列。

### 5.3 音视频和导出

- 录屏走 libpipewire + 成熟 FFmpeg API。先实现有界 SHM/MemFd 正确性路径，再启用经过实测的 DMA-BUF/EGL/VA-API 等加速；DMA-BUF 不可直接当普通线性内存 mmap。
- 像素格式、modifier、stride、crop、rotation、光标模式与时间戳在后端处理；复用帧/转换缓冲，明确队列上限、丢帧策略与停止顺序。
- M0 固定颜色与 alpha 契约：首版以 8-bit SDR BGRA/PNG 和有明确色彩标记的视频为保证范围，读取源的色彩空间、传递函数和范围。HDR/10-bit 只有在验证正确 SDR 转换或完整 HDR 链路后才标支持；否则明确不支持，不能丢弃元数据后当作正常 8-bit 图。显式转换 QImage 直通/预乘 alpha 和 BGRA 字节顺序，覆盖透明导入图、SDR/HDR 开启及混合屏场景。
- 系统声音和麦克风分别建立音源，做时间戳、重采样与混音；ScreenCast 画面流不等于附带系统音频。权限/音源不存在时提供明确状态。
- Linux MP4 首要交付可用的 30 FPS 路径，按能力选择 HEVC/H.264 并明确回退；M0 必须确定可分发的软件 H.264 兜底。GIF 沿用 16 FPS 契约和既有编码质量基线。
- 完成 mux、关闭文件并校验后才归档或发送；录制失败保留可恢复结果。视频封面异步、限尺寸、限工作量；无封面时有占位与错误反馈。
- Qt QScreenCapture 可用于对照 PoC，但官方仍标记 Wayland 捕获为实验性，不能作为本方案唯一录屏基础。KPipeWire 当前 C++23/KF6/Qt private 依赖也不直接进入本项目 C++20 主方案。

## 6. LocalSend 复用方案：采用官方核心，适配本项目边界

### 6.1 已核实的上游版本

LocalSend 当前正式版 v1.19.0（2026-11-24 发布）与 main 固定在 `44f48f18a5503c43873570ff489d27ff1983e198`。官方 App/CLI 已共用 `packages/core` 的 Rust crate `localsend 0.1.0`，并非只能参考旧 Dart 实现。协议文档 v2.2 固定在 `62bd3406ec80d62f2ed46269cdc06c4dcc391083`。

官方存在 Flutter 专用 bridge，但没有可直接接入 C++ 的通用稳定 C ABI。主方案自行维护很薄的 bridge，只选 `discovery/http` 所需 features，避免 `full` 引入 WebRTC；版本、Cargo.lock、feature 集和补丁全部锁定。crate 0.1.0 的 API 变化由该边界吸收，不能扩散到 UI/归档规则。

上游工具链固定 Rust 1.97.1，而本项目目前是 1.88.0。M0 默认验证统一 1.97.1，并在同一 Cargo workspace、锁文件与配置中将 gifski/LocalSend 作为 Rust 库依赖，生成一个聚合 staticlib；C++ 只链接这一份 Rust 静态归档，保留现有 gifski C ABI 并新增 LAN C ABI。验证依赖模式和链接裁剪后 gifski 导出仍完整、GIF 行为不变、panic/分配释放边界一致；Windows 检查 `/MT`、`+crt-static`、native-static-libs，Linux 使用 `x86_64-unknown-linux-gnu` 并匹配 glibc 基线。

统一工具链不是多个独立 Rust staticlib 可安全混链的充分条件。不得通过忽略重复符号、删除 std 对象或不稳定重命名选项掩盖冲突。统一构建不可行时先记录 ADR 并选择既定后备方案。依据见 R-OS-11；现有 gifski crate 可生成 Rust lib 的源码见 R-H-06。

### 6.2 协议与会话

主流程：发现设备 → `/register` 双向登记 → `/prepare-upload` 请求接收 → 返回 sessionId/逐文件 token → `/upload` 流式二进制 → 接收端校验并归档 → 成功。取消使用 `/cancel`。这些都是 `/api/localsend/v2/` 路由，JSON schema 和状态码直接以固定规范及官方类型为准，不再维护一份近似协议。

| 必须落实的行为 | 方案 |
| --- | --- |
| 发现 | 默认 IPv4 组播 224.0.0.167:53317/UDP；TLS 传输默认 53317/TCP，设备实际 TCP 端口以公告为准 |
| 接收控制 | 接受前只收元数据；逐文件接受/拒绝，token 只授权该会话/文件，不把本地绝对路径交给对端 |
| 内容 | PNG/GIF/MP4 原始字节流；不 Base64、不转码、不解码后重新压缩 |
| 错误 | 正确区分拒绝/认证/忙碌/限流/校验/保存；SHA 不符使用 v2.2 的 422，不能一律显示网络错误 |
| 重试 | 首版单文件重新传输；公开 v2 没有 Range/offset 断点续传，取消不能被包装成暂停后继续 |
| 成功 | 只在接收端完成归档后确认；100% 已上传与接收保存完成是两个状态 |

详细协议见 [固定的 LocalSend v2.2 规范](https://github.com/localsend/protocol/blob/62bd3406ec80d62f2ed46269cdc06c4dcc391083/README.md)（R-LS-01），不复制整份协议进项目 docs，避免字段演进后两份文档冲突。

### 6.3 官方 core 的五类必要适配：M0 硬门槛

源码核对发现，直接把 core 包一层就接入 UI 仍会违反本项目约束：

| 源码事实 | 受控改造/验收要求 |
| --- | --- |
| `FileUploadTarget::Path` 会创建或截断目标路径 | 不得传最终归档路径；只使用本次排他创建且明确拥有的暂存文件/流 |
| 发送侧 `FileContent::Stream` 只有 `Receiver<Bytes>` 并将每块映射为 Ok；Path 会异步重新打开文件 | bridge/受控补丁必须区分正常 EOF、读取失败和用户取消；持有稳定读取上下文，错误可终止 HTTP/session，不能只关闭字节队列假装读完；Android-only Fd 不能当跨平台接口 |
| `Stream` 在应用回复处理结果后才做 core 的 SHA 比对，普通 Err 会先映射 500 | 增加“核心校验后、HTTP 成功前”的提交钩子，或明确 IntegrityMismatch/IoError/Committed 的完成结果；确保错 SHA 返回 422，提交失败不返回 200 |
| `collect_to_json.rs` 直接 collect 整个 body | 在收集前限制 Content-Length 和 chunked 累计字节，并限制字段/文件数；等事件进入 C++ 才校验已经太晚 |
| `http` feature 仍包含部分 v3 路由；HTTP 默认监听 wildcard，发现网卡过滤不等于监听限制 | 显式开放本期 v2 路由，关闭 web share、内部控制和未选用 v3 入口；暴露监听地址/已建 listener，限制到用户启用的 LAN 接口 |

提交钩子必须等待长度、可用 SHA、媒体类型、flush/close 及本项目无覆盖归档完成，随后才返回成功。钩子在工作队列执行，不能同步等待 UI 线程来完成磁盘操作。

这些修改采用固定上游 commit + 版本控制中的小补丁或可追踪 fork，记录来源/理由/回归用例。`.deps` 保持可重建，禁止手改恢复目录。优先把通用改造设计成可上游化接口；本 Issue 不授权另行向上游发 Issue/PR。

若必须大面积重写 TLS、发现或协议，或上述门槛无法满足，M0 停止 UI 接入并记录 ADR，切换 Boost.Asio/Beast + TLS 的纯 C++ 备选。备选仍按同一 v2.2 契约和测试验收；不在正式产品里同时维护两套传输引擎。

### 6.4 C ABI 与线程

- opaque runtime/session handle；固定宽度整数；UTF-8 字节与显式长度；结构含 ABI 版本。Rust String/Vec、C++ STL 对象、异常和 panic 不跨边界。
- Rust 分配的数据由配套 Rust 释放函数回收；文件句柄/缓冲的借用和转移写清。ABI 枚举有未知值处理，错误码与用户文案分离。
- 复用上游流式输入/输出和背压，不先把整个文件塞进 FFI byte array。发送持有稳定媒体租约和读取上下文，直到结束；用 `Result<Bytes, io::Error>` 流或等价可靠错误/取消信号区分 EOF、读取失败、取消，读错必须中止 HTTP/session，不只关闭字节队列或异步按原路径 reopen。
- 事件投递到 C++ 服务队列，再由 UiDispatcher 转入 Ling/Qt。进度合并/限频，关键完成/错误事件不能丢弃；UI 退订不等于任务销毁。
- 一个服务拥有受限工作线程的 runtime；启用时才初始化。cancel/stop 可重入且幂等，关闭后不再投递旧事件；释放 handle 前等待其任务退出。

### 6.5 TLS 与信任

复用官方证书与 TLS pinning 实现。设备身份持久化，以实际证书 DER 的 SHA256 指纹标识；私钥保存在本用户私有配置范围。HTTPS 为本期默认且必要传输方式，不悄悄回退明文 HTTP。

目标指纹不符须在发送元数据/正文前终止；发送方身份来自实际客户端证书，不仅是 JSON 内声称的 fingerprint。首次广播仍是未核实发现，接收默认需要明确确认；设备名或 IP 不能自动建立信任。常用设备绑定经用户核对的指纹，身份改变必须重新确认，详情可查看完整指纹。

PIN、token、私钥、带敏感参数的请求 URL 不进入日志。记录任务 ID、状态码、耗时与脱敏错误即可。密钥重置、设备改名、IP 变化分别处理，不能因换 IP 误当作换身份。

### 6.6 LocalSend 桌面互通是独立验收

v1.19.0 的发送校验和已经改为可选。huhucapture 两端始终提供并核对 SHA256；与官方 LocalSend 互通时允许其省略 digest，本机仍核对长度/格式并计算本地哈希，但状态不能写成“已与发送端 SHA256 比对”。core 必须显式启用 `verify_checksums`。

基础发布要求 IPv4。上游源码中的 IPv6 组播 `ff12::fd3a:e420` 是实现扩展，应单列测试 scope/interface 与链路本地地址选择，不能称为 v2.2 文档已经保证的全部能力。采用 LocalSend 核心不等于所有 LocalSend 版本、手机或浏览器分享都自动纳入支持。

## 7. 归档、传输文件与竞态

### 7.1 发送侧

1. 选择现有受管媒体 ID，打开并确认普通文件身份、长度、类型；不接受目录、链接/重解析跳转或未完成录制。
2. 创建发送租约，使用同一稳定文件/流读取。归档文件在应用内按不可变结果管理，活动发送项在清空时明确跳过并说明原因，用户可先取消发送。
3. 可在归档后后台计算并缓存 SHA256，缓存键含文件身份/长度/修改状态；缓存可重建，不另建第二个媒体事实来源。文件变化重新校验或失败，不发送悄然替换的文件。
4. 发送与截图/录屏资源分离；只传现有成品字节。外部删除/移动/改写、磁盘读取失败必须有明确结果，不能发送空文件假成功。

### 7.2 接收侧

接收确认 → 排他暂存 → 有界写入 → 完整长度/哈希/类型检查 → flush/close → 统一 MediaHistory 导入提交 → 通知历史刷新 → HTTP 成功。

- 接收消费者以溢出安全计数逐块检查声明长度和单文件策略上限，在写入首个越界块之前终止；正常 EOF 必须恰好达到声明长度，断流/错误/取消不触发提交。`FileUploadTarget::Stream` 将长度检查交给应用，不能假设核心已经完成。
- 暂存建议在归档文件系统内的应用自有 `.incoming/<session>/<file>.part`，以便同文件系统原子提交；该子目录不进入历史扫描或清空集合。配置、信任记录、传输状态使用 AppData/XDG 私有位置。
- 远端名字只用于安全展示，最终名字仍取接收时本地 `YYYYMMDD-HHMMSS` 和冲突后缀。拒绝路径穿越、绝对路径、NUL/ADS、符号链接/重解析跳转；不把 `fileName` 拼接成保存路径。
- Linux 提交使用 `renameat2(RENAME_NOREPLACE)` 或经过验证的等价无覆盖实现；不能使用会替换目标的普通 rename 假称防冲突。Windows 保持现有无覆盖提交语义。文件系统不支持时保留暂存并报错。
- `flush` 指文件 `fsync`/`FlushFileBuffers`，不只是用户态缓冲刷新；Linux 无覆盖提交后同步必要的父目录，再返回成功，并记录文件系统能力。提交后持久化操作失败时保留原件并报告保存状态未确认，不能作为临时文件删除。
- 不仅相信扩展名/MIME；对允许的 PNG/GIF/MP4 做受限格式探测及尺寸/资源预算检查。非法或未完成媒体不进入历史；缩略图解码在后台有界执行。
- 取消/失败只清理本次明确拥有的临时项，不能递归清除陌生文件或整个归档目录。崩溃恢复依据本应用暂存清单辨认残留；已提交原件不参与临时清理。
- 新接收项保持现有 PNG 图像复制、GIF/MP4 文件引用规则。接收不自动打开、执行或写系统剪贴板。
- 返回成功的最后一刻也可能网络断开。发送端应报告“结果未确认，请查看接收端”，不自动无限重传；接收端保留已提交文件。同一有效会话/文件的重复上传不得产生第二份归档；首版允许明确拒绝已完成或正在传输的请求，不承诺重放成功回执。上游目前只接收 Pending 文件并在完成后清理会话，不能把重放 200 当成现有能力；跨会话再次主动发送仍是新的用户行为。

### 7.3 有界输入与初始预算

以下是待 M0/M5 测量校准的初始实现预算，集中在 TransferLimits/config，不散落魔法常量：

| 项目 | 初始约束 |
| --- | --- |
| 控制 JSON | 实际接收最多 1 MiB，包含 chunked；限制 header、字段长度/嵌套与整数范围 |
| 元数据 | 每会话最多 64 个文件；展示名最多 1 KiB UTF-8；大小用有界 uint64，拒绝溢出和声明/正文不一致 |
| 内容/空间 | 用户接受前检查声明总量、并发任务已预留空间与磁盘余量；单文件策略默认 32 GiB，可配置，不套用更新器 64 MiB 限制 |
| 并发 | 初始同时传输 2 个文件，等待队列有上限；接收会话繁忙/过载返回明确状态 |
| 连接与等待 | 建连约 5 秒；接收确认约 120 秒；无进度约 30 秒可取消/失败；持续有进度的大视频不设短固定总时长 |
| 数据通道 | 复用上游 512 KiB 块/有界队列；跨 FFI 也限制累计字节，不能只限队列项数 |
| UI 回调 | 进度约 5–10 Hz，完成/失败/确认事件可靠投递；哈希/文件/解码不占 UI 线程 |

限额拒绝、磁盘不足和对方主动拒绝分别呈现。首版单条发送仍需服务端文件数限制，因为网络请求不受本端 UI 限制。

## 8. 发现、网络变化与同机共存

- 只在用户启用的本地接口上发现与监听；默认排除 loopback、失效接口、VPN/隧道，允许用户明确选择。Discovery InterfaceFilter 与 HTTP bind 分别配置并验证。
- 开启设备窗立即发现，低频刷新并维护 lastSeen/可达状态；选择发送前重新确认端点。多 IP 的同一证书设备合并显示，不能一台电脑出现多张重复卡片。
- 组播不可用时提供手动 IP+端口；不默认扫描大型公司网段。AP Isolation、访客 Wi-Fi 或防火墙阻止直连时显示诊断，手动地址无法绕过这种隔离。
- 默认 TCP 53317 被 LocalSend 占用时使用可用备用端口并公告实际端口；UDP 仍使用兼容的发现端口。按 Windows/Linux 分别验证 multicast socket 复用，不能假设设置一个 SO_REUSE 标志就能共存。
- Windows 采用正常的应用防火墙授权路径，给出私有网络允许说明；Linux 给出实际监听地址/端口诊断。不得静默提权、开放公网规则或关闭系统防火墙。
- 断网重连、Wi-Fi/有线切换、网卡热插拔、DHCP 地址变化、睡眠恢复时重建相关监听/发现会话；任务保留明确失败/重试状态，不把旧 IP 永久当设备身份。
- 与官方 LocalSend 同机运行、相同设备名、两端同时发起、用户拒绝、PIN 特殊字符、证书重建均有专门回归。

## 9. 性能目标与测量方法

先在 M0 固定硬件、显示器布局、文件集、编译模式与测量方法，记录 Windows v0.0.5 基线。以下是拟定验收预算，不是现有性能结论：

| 场景 | 必须记录/达到的目标 |
| --- | --- |
| Windows，LAN 关闭 | 相同截图/导出场景 p95 耗时相对基线原则上不回归超过 10%；记录冷启动、空闲 CPU/RSS、包体、线程数；不初始化网络监听和传输 runtime |
| Linux 截图 | 记录启动到可编辑 p50/p95；将系统授权的人为等待单列；对照同硬件 Windows 的真实差异，不用缓存热启动与对方冷启动比较 |
| 录屏 | 1080p30 默认路径必须稳定；MP4 连续 30 分钟记录 CPU/GPU/RSS、丢帧、A/V 漂移、停止耗时；GIF 按 6 分钟上限验证；1080p60/4K30 作为能力/压力测试，不修改既有默认值 |
| 传输 | 固定双机/链路，1 GiB 视频和多张截图对比 LocalSend 1.19.0；初始目标稳态吞吐至少为同场景的 80%，单独给出哈希准备与端到端耗时 |
| 有界内存 | 1 GiB 与更大视频的增量 RSS 不随总文件大小线性增长；记录每条流缓冲与队列上限，初始传输额外内存预算 64 MiB |
| UI/并行任务 | 发送中仍可打开历史、截图、停止录屏；常规交互 p95 目标 100 ms 内，不在 UI 做大文件哈希或视频解码 |
| 回收 | 连续 100 次开始/取消/关闭窗口/重连后无递增线程、句柄、fd、临时文件或内存泄漏 |

如果指标未达标，报告可复现 profile 与平台能力，针对格式转换、磁盘重复读取、FFI 块拷贝、UI事件洪泛优化。不能通过降低既有帧率、丢弃备注、把整个视频读入内存或关闭校验来伪造性能一致。

## 10. 验证矩阵

### 10.1 分层自动化

- 共享 core：现有 9 个程序分别在 MSVC 与 Linux C++20 下运行；新增状态/文件名/几何边界测试仅覆盖真实跨平台规则。
- Windows：保留 Release/Debug、原生渲染、单 EXE 启动、真实 GUI/剪贴板、下载及打包门槛；跨屏捕获修复不能回归。
- Linux：CMake/Ninja 构建；core/平台边界检查、Qt 离屏编辑导出、X11 原生窗口、portal 请求/取消/会话失效测试；Qt 离屏/Xvfb 不替代真正 Wayland。
- 协议：改编上游 v2_server、v2_tls_pinning、discovery、event_backpressure、connections 用例，补充 C ABI 生命周期、提交钩子、体积限制、路由 allowlist 与监听范围测试。
- 传输集成：本机双实例/隔离临时目录的真实 TLS、流式 I/O、错误 SHA/长度、拒绝、取消、断网、磁盘满、重名、提交失败、回包丢失；测试只清理其自己创建的样本。
- 互操作：固定官方 LocalSend v1.19.0 桌面端或其 CLI 作测试对端；测试工具进程不进入正式产品运行架构。

### 10.2 实体设备与桌面

| 维度 | 最少覆盖 |
| --- | --- |
| 平台 | Windows 10/11；已固定版本的 GNOME Wayland、Plasma Wayland、X11 |
| 双屏 | 同缩放、混合100/125/150/200%、负坐标、纵向屏、主屏切换、热插拔、拖动跨屏；验收没有跳回/坐标漂移 |
| 图像/编辑 | 中文/英文长备注、IME、缩放、透明像素、奇数尺寸、完整批注、二维码、长图、撤销/重做；不截断导出 |
| 权限 | portal允许/拒绝/取消/超时/撤销，会话被关闭；F1冲突/不支持、无托盘、无可用音源 |
| 音视频 | 系统声+麦克风、静音、录制前音源选择、设备消失、锁屏/睡眠/恢复后明确停止或重建；MP4 30分钟、GIF 6分钟与MP4 120分钟上限、编码回退与停止落盘 |
| LAN方向 | Win→Linux、Linux→Win、Win→Win、Linux→Linux；先单条PNG/GIF/MP4，再多文件 |
| LAN环境 | 有线/Wi-Fi、组播正常/受阻、手动地址、端口冲突、LocalSend共存、多网卡/VPN、睡眠重连 |
| 数据保护 | 中文/空格路径、重定向Documents/Downloads、同秒冲突、外部改写、在传文件清空、进程中断、残留part |
| 协议差异 | 错/缺SHA、错误PIN/token、证书变化、未接受正文、超长JSON/chunked、非法类型/文件名、未开放路由 |

暂停/继续及录制中切换音源不作为隐含新增功能；需要时另列用户故事与验收。

每份验收证据包含源码 SHA、OS/桌面/portal/PipeWire/Qt/驱动版本、硬件、命令、实际结果、截图/日志和未执行项。第一次宣布 Linux 正式支持之前完成实体桌面/双机验收；后续修改采集、输入或协议后重跑相关矩阵。

## 11. 构建、打包、更新与发布

### 11.1 可复现构建

- Windows 继续以现有 MSBuild/PowerShell 为入口；Linux 新增 CMake/Ninja 与 `scripts/build-linux.sh`、`test-linux.sh`、`package-linux.sh` 等职责对应入口。共享源显式列举，平台目标有清晰链接边界。
- 扩展现有依赖锁文件，分别记录 OS/target、源码 commit、工具链、Cargo.lock/feature、Qt/FFmpeg/PipeWire 构建参数、补丁与来源。依赖恢复到 `.deps/`，构建/测试/打包产物放在 `artifacts/`，不写入生产源码目录。
- 版本继续读取 `build/windows/Version.props` 的唯一值，由构建生成 Linux 版本资源/元数据；本期不再增加另一份手写 version.json。网络协议版本与产品版本分开。
- Linux 首个下载形态选 AppImage，使用 linuxdeploy + Qt plugin 形成 AppDir并打包，显式验收 XCB/Wayland plugins。随包动态 Qt 库、字体回退、desktop entry、SVG/PNG icon 与稳定 app-id 均要测试。
- AppImage 不会解决 glibc、GPU驱动或桌面 portal 服务缺失。明确最低基线；提供免 FUSE 的解包运行说明。deb/rpm/Flatpak 可后续扩展，不让首版同时维护多套安装/升级机制。

### 11.2 同源聚合发布

扩展现有工作流为 Windows/Linux 构建任务和一个聚合发布任务。发布必须等待两端同一 SHA 的必需门槛通过，统一创建 tag/draft、上传核验完整资产，再公开为 latest。不能两个 workflow 各自创建同名 release，也不能 Windows 先发布一个缺 Linux 的 latest。

| 资产 | 作用 |
| --- | --- |
| `huhucapture.exe`、`huhucapture-vX.Y.Z-windows-x64.zip` | 保留 Windows 单 EXE 与便携包资产名，兼顾既有更新器 |
| `huhucapture-vX.Y.Z-windows-x64-symbols.zip` | 同次构建 PDB，用于 Windows 故障定位 |
| `huhucapture-vX.Y.Z-linux-amd64.AppImage` | Linux x86_64 用户入口 |
| `huhucapture-vX.Y.Z-linux-amd64-debug.tar.zst` | 对应 Linux 调试符号，普通用户无需下载 |
| `build-info.json`、`build-info-linux-amd64.json` | Windows 保留旧名，Linux 独立命名；标记OS/架构、源SHA、工具链、依赖与资产hash |
| `SHA256SUMS.txt` | 聚合所有平台产物的校验值，不能被某个平台覆盖 |
| 对应依赖源码/补丁包 | 按已确认的分发许可提供完整对应源码、修改和构建参数，随发行说明明确取得方式 |

发布脚本从固定五资产白名单改为明确的平台资产清单校验；核对同源 SHA、版本、架构、符号匹配、许可与哈希，不用通配符接纳任意文件。资产架构名 `windows-x64`、`linux-amd64` 明确映射到内部 X86_64 目标。

### 11.3 平台更新

Windows 保留当前下载到系统 Downloads、校验、手工替换语义。Linux 按 OS/架构/包形态选 AppImage，下载到实际 DownloadLocation，校验后显示位置与运行/替换说明；不能下载 EXE 或覆盖包管理器拥有的安装文件。包大小预算按平台资产设置，不沿用 Windows 64 MiB 上限。

首个 Linux 版本发布前，latest 可能只有 Windows 资产：Linux 更新验证应覆盖“无匹配稳定资产”的真实分支，并用本次构建包进行完整下载/校验集成；发布后补 latest 下载烟测。不能把尚未发布的 Linux latest 文件作为上传它自己的前置条件。Windows 现有真实更新下载门槛继续保留。

## 12. 分阶段任务与依赖

| 阶段 | 可直接认领的工作 | 产出与完成条件 | 依赖 |
| --- | --- | --- | --- |
| M0 调研验证/选型冻结 | Linux Qt+portal/PipeWire最小闭环；LocalSend C ABI双平台PoC；工具链/依赖许可/性能基线 | 截图、录屏、LAN三个PoC与ADR，固定版本、五类必要core适配、最低Linux基线和实际测试记录；硬门槛不满足先调整方案 | 无 |
| M1 共享边界 | 抽取媒体/设置/语言/编辑文档模型、平台端口和UiDispatcher；Linux core构建 | Windows行为与测试保持通过；Linux可链接共享层；禁止依赖检查通过 | M0 |
| M2 Linux截图闭环 | 原生入口/单实例/托盘回退、Qt设置/编辑/历史、X11/Wayland截图、PNG复制归档、QR、热键 | 截图→编辑→归档→复制→历史→回收完整可用，DPI/权限状态正确 | M1 |
| M3 Linux媒体能力 | 音视频采集/编码、GIF/MP4、封面、长图、贴图能力与回退 | 默认录屏稳定、停止后可播放、完整导出及能力矩阵有证据 | M1；UI集成接M2 |
| M4 Windows LAN闭环 | 共享TransferService、Rust适配、身份/发现/设备窗、接收确认、归档提交 | Windows双实例/双机单条媒体全流程及失败/取消/安全边界通过 | M0、M1；可与M2/M3并行 |
| M5 双平台集成 | Linux接同一TransferService，Win↔Linux；多文件、兼容LocalSend附加验收 | 双方向媒体完整性/文件保护/性能通过；附加兼容范围单独记录 | M2、M3、M4 |
| M6 发行与文档 | AppImage、符号、聚合release、平台更新、回归矩阵、实体设备验收 | 同SHA全部资产、校验与许可完整，README/维护文档和验收说明一致 | M5 |

每阶段使用可审查的小 PR，避免一个大提交同时改 Windows 渲染器、网络、Linux UI 和发布。M4 可以先为现有 Windows 提供发送能力，但只有 M5/M6 完成后才能把本 Issue 的 Linux+跨平台目标标为完成。

### M0 的停止/通过条件

- [ ] Windows/Linux 两平台能构建 C++ 调用样例；真实应用链接组合同时验证 GIF 导出与 LAN，独立网络小样例不足以验收聚合 Rust staticlib。Windows 单 EXE/CRT、Linux依赖边界通过。
- [ ] 真实 v2 TLS传输与持久设备身份可用；证书不符在发送元数据之前失败。
- [ ] 错SHA返回422且没有正式归档；磁盘/提交失败不返回成功；无SHA互操作语义准确。
- [ ] 控制体积限制在collect之前生效；实际监听接口/公开路由明确；同机LocalSend端口冲突可用。
- [ ] ABI开始/取消/停止、UI退订、进程退出无悬挂、越界或泄漏；流式内存实测有界。
- [ ] GNOME/Plasma的截图/录屏/热键能力实测；默认Linux包、编码器/回退、发行许可与工具链定案。

### 本 Issue 的完成定义

- [ ] 上述发布硬门槛和用户故事形成闭环；必要权限/平台限制有实际行为与说明。
- [ ] 归档只有一份业务规则，Windows/Ling、Linux/Qt、Rust/core 类型没有穿透公共模型。
- [ ] 现有 Windows 功能与跨屏拖动修复保持通过，新增发送未破坏紧凑布局。
- [ ] 接收结果完整校验、无覆盖提交、历史可查，取消/失败/清空只作用于明确拥有的文件。
- [ ] 协议/ABI/平台原生/实体双机证据各自记录，性能预算与未支持能力如实公布。
- [ ] 同源双平台构建、符号、元数据、哈希和依赖来源/许可完整。
- [ ] 文档更新：AGENTS/CONTRIBUTING/README、docs/architecture.md、conventions.md、design.md、media-history.md、building.md、validation.md、updates.md；新增必要的 docs/linux-platform.md、docs/lan-transfer.md，并加入 docs/readme.md。

文档只记录平台差异、架构取舍、职责、协议兼容/失败语义、所有权和验证边界；代码字段/API清单直接链接实现，协议原文直接链接固定上游。

## 13. 复用清单、来源与许可边界

以下 URL 均可直接定位来源。GitHub 实现尽量固定到本次审阅的 commit；官方规范/平台文档为调研时在线版本。实施时锁定依赖，记录版本、来源、许可证、改动补丁及升级办法，不直接追随 main。

### 13.1 候选方案比较

| 候选 | 本期判断 | 可借鉴内容与边界 |
| --- | --- | --- |
| 官方 LocalSend Rust core | 主方案，先通过 M0 五类适配验证 | 已具备发现、HTTP/TLS、传输与相关测试；复用其核心，不移植 Dart/Flutter 应用或整套 UI |
| harbour-localsend | C++/Qt 参考实现 | MIT；参考协议分层与 Qt 交互，基线实现为协议 2.1，不能当作完整 2.2 核心直接替换 |
| Haiku LocalSend | 原生 C++ 架构参考 | MIT；参考会话和 HTTP 抽象；Haiku 平台代码与任务模型需重审，不直接引入为跨平台 SDK |
| LANDrop 历史开源版本 | 发现/传输 UX 参考 | BSD-3-Clause；仓库明确不是现行最新版，且使用不同协议；不能把它当作受维护的 LocalSend 兼容核心 |
| Boost.Beast/Asio + TLS | 官方 Rust 核心适配不可控时的后备 | BSL-1.0；维护成本更高，需要自己实现协议、配额、证书和兼容测试，只保留一个生产传输栈 |
| cpp-httplib | 较小 C++ HTTP 实现参考 | MIT；不能仅以“单头文件”替代异步、背压、取消、TLS 与并发限制设计，不在 UI 线程处理阻塞请求 |
| Qt 6 Widgets | Linux UI 主方案 | 不替换 Windows Ling，不引入整套 KDE 或 Qt WebEngine；按实际 Qt 模块选择和发行义务打包 |
| 将 Ling 移植 Linux / 全应用改 Flutter、Electron | 本期不选 | Ling 底层是 Windows 专用能力；直接移植或重写整个产品会扩大范围，削弱现有原生采集与编辑路径的复用 |

### 13.2 许可证与代码来源

- huhucapture 根 LICENSE 为 MIT，不代表整个发行二进制及全部依赖都是 MIT。现有 third_party/NOTICE.md 已列出静态链接 gifski 的 AGPL-3.0-or-later，实施前必须将当前依赖义务一起核查。
- 官方 LocalSend 仓库为 Apache-2.0；引入固定源码及必要补丁时保留其 LICENSE、适用 NOTICE 和原始归属，明确改动；其 Rust 第三方依赖也进入依赖清单。
- Qt 开源模块分别检查 LGPL/GPL/商业许可选项；本方案优先满足 LGPL 条件的模块及动态部署。动态链接本身不替代对应源码、修改说明、重新链接/替换等实际适用义务。
- FFmpeg 按实际 configure、编码库和链接方式确认许可证，不启用不可再分发的 nonfree 组合；硬件编码支持也必须与最终可分发构建一致。是否启用 GPL 编码库在 M0 明确决定。
- Flameshot、ksnip、OBS、Spectacle/KPipeWire 的许可按具体文件确认。下表默认仅借鉴架构和 API 用法；如要复制源码，先决定兼容的派生许可、来源标注和对应源码交付，不能抹掉版权头后当成独立 MIT 代码。
- 可直接复用的代码、改过的代码和仅参考的实现分别记录在 third_party/NOTICE.md 与架构文档；发布相应依赖源码/补丁及构建说明，致谢不能替代许可义务。

### 13.3 本项目基线（固定 SHA）

| 编号 | 要核对的规则/实现 | 直接 URL |
| --- | --- | --- |
| R-H-01 | 工程约束与职责 | [AGENTS.md](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/AGENTS.md) · [CONTRIBUTING.md](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/CONTRIBUTING.md) · [docs/architecture.md](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/docs/architecture.md) · [docs/conventions.md](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/docs/conventions.md) |
| R-H-02 | 历史归档与紧凑界面 | [docs/media-history.md](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/docs/media-history.md) · [docs/design.md](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/docs/design.md) · [src/services/MediaHistory.h](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/services/MediaHistory.h) · [src/services/MediaHistory.cpp](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/services/MediaHistory.cpp) · [src/ui/WinClipboard.cpp](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/ui/WinClipboard.cpp) |
| R-H-03 | 编辑/绘制与录制后端 | [src/services/AnnotationRenderer.h](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/services/AnnotationRenderer.h) · [src/editor/shapes/ShapeBase.h](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/editor/shapes/ShapeBase.h) · [src/recording/CapVideo.cpp](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/recording/CapVideo.cpp) · [src/recording/VideoMp4.cpp](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/recording/VideoMp4.cpp) · [src/recording/VideoGif.cpp](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/recording/VideoGif.cpp) · [src/ui/toolbars/ToolVideo.cpp](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/ui/toolbars/ToolVideo.cpp) |
| R-H-04 | 工具链、版本与 Windows 发布 | [build/dependencies.lock.json](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/build/dependencies.lock.json) · [build/windows/Version.props](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/build/windows/Version.props) · [scripts/restore.ps1](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/scripts/restore.ps1) · [scripts/build.ps1](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/scripts/build.ps1) · [scripts/package.ps1](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/scripts/package.ps1) · [scripts/publish-release.ps1](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/scripts/publish-release.ps1) · [.github/workflows/windows.yml](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/.github/workflows/windows.yml) |
| R-H-05 | 更新与第三方归属 | [src/services/Update.cpp](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/src/services/Update.cpp) · [third_party/NOTICE.md](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/third_party/NOTICE.md) · [LICENSE](https://github.com/NAMEWTA/huhucapture/blob/0efaf45aae1062436da8238814bba17c325fe4d3/LICENSE) |
| R-H-06 | 既有 gifski Rust lib/staticlib、feature 与 AGPL 许可来源 | https://github.com/ImageOptim/gifski/blob/1060eab4500a20f27e2fa3ab7e85473d0e921cbd/Cargo.toml |

### 13.4 LocalSend 协议、核心及必要补丁定位

| 编号 | 用途 | 直接 URL |
| --- | --- | --- |
| R-LS-01 | 固定公开协议 v2.2，公开契约优先于内部实现 | https://github.com/localsend/protocol/blob/62bd3406ec80d62f2ed46269cdc06c4dcc391083/README.md · https://github.com/localsend/protocol/blob/62bd3406ec80d62f2ed46269cdc06c4dcc391083/CHANGELOG.md |
| R-LS-02 | 本次核对的正式发行 v1.19.0 | https://github.com/localsend/localsend/releases/tag/v1.19.0 |
| R-LS-03 | 核心依赖/features、Rust 工具链、Apache-2.0 | [packages/core/Cargo.toml](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/Cargo.toml) · [rust-toolchain.toml](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/rust-toolchain.toml) · [LICENSE](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/LICENSE) |
| R-LS-04 | C++ 不复用的 Dart 绑定，仅参考集成边界 | [packages/localsend_isolates/rust/Cargo.toml](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/localsend_isolates/rust/Cargo.toml) · [packages/localsend_isolates/rust/src/api/server.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/localsend_isolates/rust/src/api/server.rs) |
| R-LS-05 | 发现、接口筛选与 multicast | [packages/core/src/discovery/mod.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/discovery/mod.rs) · [packages/core/src/multicast/mod.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/multicast/mod.rs) |
| R-LS-06 | HTTP listener/路由及 v2 行为，收窄监听与路由 | [packages/core/src/http/server/mod.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/http/server/mod.rs) · [packages/core/src/http/server/v2.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/http/server/v2.rs) |
| R-LS-07 | 写文件/流回执/校验顺序及 metadata body 上限补丁 | [packages/core/src/http/server/common/save.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/http/server/common/save.rs) · [packages/core/src/http/server/common/collect_to_json.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/http/server/common/collect_to_json.rs) · [packages/core/src/model/transfer.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/model/transfer.rs) |
| R-LS-08 | 证书生成、实际 TLS peer pinning 与 client 验证 | [packages/core/src/crypto/cert.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/crypto/cert.rs) · [packages/core/src/http/client/server_cert_verifier.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/http/client/server_cert_verifier.rs) · [packages/core/src/http/server/common/client_cert_verifier.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/src/http/server/common/client_cert_verifier.rs) |
| R-LS-09 | 优先移植/扩充的上游协议与并发测试 | [packages/core/tests/v2_server.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/tests/v2_server.rs) · [packages/core/tests/v2_tls_pinning.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/tests/v2_tls_pinning.rs) · [packages/core/tests/discovery.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/tests/discovery.rs) · [packages/core/tests/event_backpressure.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/tests/event_backpressure.rs) · [packages/core/tests/connections.rs](https://github.com/localsend/localsend/blob/44f48f18a5503c43873570ff489d27ff1983e198/packages/core/tests/connections.rs) |

### 13.5 Linux 原生项目：借鉴点与不应照搬的部分

| 编号 | 项目与复用方式 | 直接 URL |
| --- | --- | --- |
| R-LX-01 | Ling Windows-only 边界，说明为什么新增 Linux UI | https://github.com/xland/Ling/blob/2ae45005b2863b004b4432bfe85d6e63d7ee44ca/README.md |
| R-LX-02 | Flameshot：X11/portal 截图流程；GPL-3.0，默认参考模式，不能照搬空 wayland: parent handle 等兼容写法 | https://github.com/flameshot-org/flameshot/blob/dcc3bd3175495e04832c4aac0868f1dd15aba2ca/src/utils/screengrabber.cpp |
| R-LX-03 | ksnip：image grabber 分发与 Qt 剪贴板；仓库 GPL-3.0，按文件许可核查；私有 GNOME/KDE 路径不是通用 Wayland API | https://github.com/ksnip/ksnip/blob/059f022cb9c4bdd30d3e8311eb9199ca92fed4f3/src/backend/imageGrabber/ImageGrabberFactory.cpp · https://github.com/ksnip/ksnip/blob/059f022cb9c4bdd30d3e8311eb9199ca92fed4f3/src/gui/clipboard/ClipboardAdapter.cpp |
| R-LX-04 | OBS：portal 生命周期、PipeWire/DMA-BUF、XSHM；这些文件 GPL-2.0-or-later，仅以采集机制为参考，不整体嵌入 OBS | https://github.com/obsproject/obs-studio/blob/0c790bd0151fb9f574867e025ecf57e6eedc58e2/plugins/linux-pipewire/screencast-portal.c · https://github.com/obsproject/obs-studio/blob/0c790bd0151fb9f574867e025ecf57e6eedc58e2/plugins/linux-pipewire/pipewire.c · https://github.com/obsproject/obs-studio/blob/0c790bd0151fb9f574867e025ecf57e6eedc58e2/plugins/linux-capture/xshm-input.c |
| R-LX-05 | Spectacle：视频平台抽象；该文件 LGPL-2.0-or-later，KWin 特有路径不能代表 GNOME 支持 | https://github.com/KDE/spectacle/blob/6d11aeaed49073be88cfb8ea80bb86502062b21d/src/Platforms/VideoPlatformWayland.cpp |
| R-LX-06 | KPipeWire：封装参考；当前构建要求 C++23/Qt 私有及 KDE 依赖，本期不直接引入；具体许可按文件核查 | https://github.com/KDE/kpipewire/blob/77fad357a469b9010ed3f42d4d098ef93398b58a/src/pipewirerecord.h · https://github.com/KDE/kpipewire/blob/77fad357a469b9010ed3f42d4d098ef93398b58a/CMakeLists.txt |

### 13.6 平台规范与发行依据

| 编号 | 用途 | 直接 URL |
| --- | --- | --- |
| R-OS-01 | Screenshot portal 与版本能力 | https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Screenshot.html |
| R-OS-02 | ScreenCast portal、授权/session/PipeWire node | https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.ScreenCast.html |
| R-OS-03 | GlobalShortcuts portal、实际绑定与窗口 parent identifier | https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.GlobalShortcuts.html · https://flatpak.github.io/xdg-desktop-portal/docs/window-identifiers.html |
| R-OS-04 | PipeWire DMA-BUF 格式、modifier 和同步 | https://docs.pipewire.org/devel/page_dma_buf.html |
| R-OS-05 | Qt Linux/编译器/glibc 支持基线 | https://doc.qt.io/qt-6/supported-platforms.html |
| R-OS-06 | Qt 截屏后端实验边界、Wayland 窗口定位与系统拖动 | https://doc.qt.io/qt-6/qscreencapture.html · https://doc.qt.io/qt-6/application-windows.html · https://doc.qt.io/qt-6/qwindow.html |
| R-OS-07 | DPI、剪贴板、托盘、系统路径、回收 | https://doc.qt.io/qt-6/highdpi.html · https://doc.qt.io/qt-6/qclipboard.html · https://doc.qt.io/qt-6/qsystemtrayicon.html · https://doc.qt.io/qt-6/qstandardpaths.html · https://doc.qt.io/qt-6/qfile.html#moveToTrash |
| R-OS-08 | AppImage/Qt 部署参考，审查后固定 commit | https://github.com/linuxdeploy/linuxdeploy · https://github.com/linuxdeploy/linuxdeploy-plugin-qt |
| R-OS-09 | Qt/FFmpeg 许可与对应源码要求 | https://www.qt.io/development/open-source-lgpl-obligations · https://www.qt.io/development/download-open-source · https://ffmpeg.org/legal.html |
| R-OS-10 | Linux 登录自启与 Qt 像素/alpha 格式 | https://specifications.freedesktop.org/autostart/latest/ · https://doc.qt.io/qt-6/qimage.html#image-formats |
| R-OS-11 | Rust 聚合 staticlib、外部链接器与 CRT 边界 | https://doc.rust-lang.org/reference/linkage.html#mixed-rust-and-foreign-codebases |

### 13.7 其他局域网实现与后备网络库

| 编号 | 参考范围 | 直接 URL |
| --- | --- | --- |
| R-ALT-01 | harbour-localsend：MIT，C++/Qt protocol、discovery、TLS | https://github.com/nicosouv/harbour-localsend/blob/2c5b17c91bc9ea75ea30b28eed2d482ff96ab6cf/src/protocol.cpp · https://github.com/nicosouv/harbour-localsend/blob/2c5b17c91bc9ea75ea30b28eed2d482ff96ab6cf/src/discovery.cpp · https://github.com/nicosouv/harbour-localsend/blob/2c5b17c91bc9ea75ea30b28eed2d482ff96ab6cf/src/tlsclient.cpp |
| R-ALT-02 | Haiku LocalSend：MIT，发送会话/HTTP 接口设计 | https://github.com/atomozero/LocalSend/blob/2546afa1c2606cde20379d79d1ecd45f4b58bdac/src/client/UploadSession.cpp · https://github.com/atomozero/LocalSend/blob/2546afa1c2606cde20379d79d1ecd45f4b58bdac/src/net/IHttpClient.h |
| R-ALT-03 | LANDrop 历史仓库状态与发现实现，BSD-3-Clause | https://github.com/LANDrop/LANDrop/blob/92f5faeab91d79fcf9a42286bd194c3960ddc1c1/README.md · https://github.com/LANDrop/LANDrop/blob/92f5faeab91d79fcf9a42286bd194c3960ddc1c1/LANDrop/discoveryservice.cpp |
| R-ALT-04 | 后备 C++ HTTP/TLS 的官方示例/流式 body 文档 | https://github.com/boostorg/beast/tree/master/example · https://www.boost.org/doc/libs/latest/libs/beast/doc/html/beast/using_http/message_containers.html · https://github.com/yhirose/cpp-httplib |

实施 PR 应在描述中标明本节来源编号、实际引入的 commit、复制/修改范围及新增测试；若试验推翻主路线，先更新 ADR 与本 Issue 的结论，再改变依赖与平台边界。


## 原始讨论

### @NAMEWTA · 2026-11-25T04:55:31Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7153287808
- 更新 · 2026-11-25T04:55:31Z

### 补充实施进度（主架构以 #5 为准）

关联 Draft PR #6；当前验证提交 `47b543b698d47c664d33f6431485bb1abcb9872e`。

LocalSend 官方 core 已按固定提交 `44f48f18a5503c43873570ff489d27ff1983e198` 引入，保留逐文件 blob、Apache-2.0 许可和可重放补丁。原生入口限定 IPv4 / TLS / v2；控制体、文件流、发现存储、后台回拨和关键终态均有资源边界。接收成功需要完整长度 / 可选发送端摘要 / 类型检查，再由应用实际消费 verification 并返回提交结果，不能仅因流 EOF 或提前 receipt 就 ACK。

[真实 Rust 1.97.1 --locked CI](https://github.com/NAMEWTA/huhucapture/actions/runs/45549333077) 已在 Linux（189 项）和 Windows（188 项）通过；修复了首轮 CI 捕获的提前 receipt 时序漏洞，保留 HTTP 500 回归。两端实际生成的 Cargo.lock 完全一致。共享 FileCommitter 已有两平台实现，Linux 覆盖同步失败 / 并发重名等真实文件系统路径；尚需完整媒体解码和接收归档服务接入。

Linux 部分按 #5 使用 Qt + 固定 libportal，已有源码补丁构建、截图 / ScreenCast 控制面与真实 D-Bus 故障检查；**这不代表 PipeWire 已消费帧、实际桌面授权或 Linux 安装包已完成**。Qt Wayland 父窗同步导出与 GIO 总线断开退出风险正在后续修复。

尚未完成：聚合 gifski / LocalSend 单 Rust staticlib 与 C ABI、Qt 设备发现 / 确认 / 进度界面、历史发送 / 接收导入、P10a 两台机器和三种平台组合、P10b 固定官方客户端互操作。当前 TLS 测试是本机真实网络集成测试，未把它标成双机器或官方互操作通过。本 Issue 保持打开，必要验收完成前不发布或宣称兼容。

### @NAMEWTA · 2026-11-25T06:38:50Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7155010367
- 更新 · 2026-11-25T10:37:58Z

跨平台补充进度（2026-11-25），主实施与依赖以 #5 / Draft PR #6 为准。当前开发提交 e23d0bf66854e2e8b67f23b8c8b4a92dc67066a6。

[6d2283f Native 工作流](https://github.com/NAMEWTA/huhucapture/actions/runs/45591913394)的 Windows / Linux 两端均已实际通过，包含 LocalSend + gifski 单一 Rust 聚合库、真实 Qt ABI、TLS/文件传输、严格媒体检查、归档、持久身份/信任、真实网卡配置、端口占用和共享设备/确认/进度界面。应用持有的 LanController 及两个生产控制器的真实 loopback 旅程也已执行通过。它们不代替两台实体机器验收。

[6d2283f Qt](https://github.com/NAMEWTA/huhucapture/actions/runs/45591913477)中 Linux Debug 为 52/53，真实 XTEST 热键激活失败；e23d0bf 修复映射重查不应淘汰未改变 grab 的合法输入，并继续使用真实 X server 回归，尚待复验。[51eabbf Qt](https://github.com/NAMEWTA/huhucapture/actions/runs/45588774217)的 Sway 父窗生命周期以及独立 PNG/URI 接收已通过；完整 Wayland 剪贴板仍因文本测试就绪条件失败，e23d0bf 已按固定 Qt 源码修正 MIME 规范化判断，保留完整文本校验。后续 PipeWire/Release 流程不能记为已经跑通。

本次同时接入 Portal 初始化/请求/回调实际排空、关闭准入、共享 GIF 编码及完整文件所有权。Linux 开发 SDK 的后续运行发现 XTEST SONAME 链接缺失，本次修复打包与恢复检查；SDK 仍仅是开发依赖，不能作为 Linux 安装包。实际新 CI：[Qt](https://github.com/NAMEWTA/huhucapture/actions/runs/45596538507)、[Native/GIF](https://github.com/NAMEWTA/huhucapture/actions/runs/45596538478)、[SDK](https://github.com/NAMEWTA/huhucapture/actions/runs/45596530225)。

正式应用、Linux 实际录屏/音源/长截图和完整安装链继续集成。GNOME/Plasma 用户授权、Windows↔Linux / Windows↔Windows / Linux↔Linux 实体互传仍未验收；P10a 保持首发必要门槛。固定 LocalSend v1.19.0 官方互操作属于独立 P10b，未完成，不宣传完全兼容。main/正式 Release 未变，本 Issue 保持打开。

### @NAMEWTA · 2026-11-25T10:33:42Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7159864278
- 更新 · 2026-11-25T15:59:18Z

恢复成果保存在草稿[PR #7](https://github.com/NAMEWTA/huhucapture/pull/7)。最新head `6b7acf2371df6ca228cd6537f605f68e88fc21d4`，实际merge `215d1a7c267f8d4b926a64db63b85903d950ed51`；**该提交五条CI均completed/success**。Issue #5仍是唯一主计划，#6独立工作保留；main和正式v0.0.5未变。

### 最新 Linux 与互传实测

- [Linux完整应用job139320574418](https://github.com/NAMEWTA/huhucapture/actions/runs/45645209950/job/139320574418)整job成功：**79/79，39.28s**；无测试生产配置、安装树OpenSSL TLS/不可信证书拒绝、实际DEB/AppImage构建和提取、来源收集与上传均通过。
- [Qt/PipeWire](https://github.com/NAMEWTA/huhucapture/actions/runs/45645209968)：Linux Debug/Release各 **59/59**；Windows各 **53/53**。Linux两配置真实Sway父窗/剪贴板、capture/resize/daemon-loss全部通过；buffer出队/归还匹配、源PTS/MemFd、格式/尺寸变化与销毁后帧保留成功。physicalDisplay/audioTested仍false。
- [Native aggregate](https://github.com/NAMEWTA/huhucapture/actions/runs/45645209986)：双平台Rust真实TLS/文件系统及各 **4/4 Qt**；完整Windows应用也 **70/70**，实际首次身份、二次信任和QSaveFile私有暂存均通过。受控回环不替代物理多网卡/双端；历史偶发接收失败未被直接宣称根因消除。
- [本轮Windows原始MP3→Linux](https://github.com/NAMEWTA/huhucapture/actions/runs/45645209950/job/139329389327) **1/1，0.06s**，原始字节及manifest已核对，完整解码有效文件并拒绝后段损坏；[完整媒体](https://github.com/NAMEWTA/huhucapture/actions/runs/45645210062)两平台Debug/Release各 **2/2**。

### 来源闭环与剩余材料

最新来源步骤已成功，CLI仍明确incomplete-bundle-retained、complete=false。源码tar120,633,744B，SHA `b6a858a710fa10f65cdd1059f78e5d07ae6d7b43ea689ba8e58799444c182d76`；来源artifact15038098895，192,814,500B。当前仅核对实际日志和GitHub上传元数据，未重复下载大ZIP，也未补猜日志未打印的gap集合或fetch前后记录。

上一af704b3 / 实际11e261e7来源artifact15036777781已做完整独立流式核验：502个ZIP文件、32,190个内层文件/链接、31,780个唯一组件文件、408份材料；368原crate锁SHA、368个实际registry vendor视图与gifski其余源字节逐文件匹配。vendor369包/18,754文件；原report记录fetch/vendor/collector均exit0，缺100原crate补齐为0，原metadata271/锁371及源码/锁不变。runtime23源码文件逐一匹配31,069B原tar。

该已验清单保留40个具体缺项：13来源组件（含AppImage六项静态来源和mimalloc）、14 vendor许可文字/绑定、8source/build receipts、1runtime静态闭包receipt、2Cargo replay、1实际build identity、1最终部署树/逐文件来源映射。gifski上游LICENSE已归档，vendor绑定仍未完成；固定Cargo比较策略不替代实际离线重放。新head的来源脚本和依赖锁与此档案相同，但两轮内容核验范围仍分别标识。

### Windows 集成及发布边界

[最新完整Windows job](https://github.com/NAMEWTA/huhucapture/actions/runs/45645209950/job/139320573842)整job成功。真实NSIS setup/portable/symbols与manifest/build-info字节一致；实际首次安装、同目录重装保留用户文件、拒绝更换目录、旧卸载器隔离、当前卸载五项全部通过。原UTF8报告passed=true且中文路径保留，控制台ASCII JSON解析结果完全一致，最终输出错误已消除。

所有包仍为developmentOnly=true。真实GNOME/Plasma授权、物理双端/多网卡、音源组合/长时同步、性能和跨版本/干净机器安装仍未验收；完整对应源码与P11a完整新包正例仍未闭合。保持Draft和主计划发布门槛，不以CI成功替代实体桌面验收或提前删除旧架构。

### @NAMEWTA · 2026-11-25T12:24:28Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7162331435
- 更新 · 2026-11-25T12:24:28Z

Linux/局域网补充进展继续通过主计划 #5 的 Draft PR #6 实施，最新提交 c71d20f799adb3d5f569ea21a7f24d2681e6050a。

Linux 已把同一个授权 LiveCaptureSource 接入共享滚动/录制工作区，新增原生 X11 采集与滚动输入、PipeWire 真实音频图、完整 Qt 安装树、DEB/AppImage 开发包和包内 TLS 校验入口；LAN 服务也接入应用统一空闲/退出判断，正在传输时不触发后台更新。具体实际通过项、失败项和 CI 链接见 [本批验证记录](https://github.com/NAMEWTA/huhucapture/pull/6#issuecomment-7162320657)。

本地缺少可用 X11/Wayland 与物理音频环境，DEB 系统 ABI 依赖审计也因缺少 dpkg 系统包记录而失败。这些均未标记通过。Wayland 隐藏界面后的帧栅栏、完整真实桌面旅程及双机 Windows↔Linux LAN 的发现/确认/传输/取消/完整性验收继续进行；本 Issue 保持开放，架构和完成条件仍以 #5 为准。

### @NAMEWTA · 2026-11-25T13:08:20Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7163345412
- 更新 · 2026-11-25T13:08:20Z

按主计划 Issue #5 / PR #6 继续推进，最新集成提交 `1f516bf5799551af1776839f56a21a16e652a4c1`。

上一轮实际完整 Qt Linux 构建和无测试生产构建成功，开发 DEB、AppImage、符号及校验清单已生成；未宣称安装、物理桌面或跨端验收。全应用 Linux CTest 85/86，真实 X11 录制在封面转换发现堆损坏；已用真实视频复现并改为 FFmpeg 官方对齐缓冲。PipeWire 实际音源图检查的归属查询改为 Node → Client → 服务端记录的 PID，保持真实节点身份核对。

LAN 新修复针对已复现的 TLS 取消 403 响应在关闭阶段丢失：完成发送后有界半关闭/排空，新增真实 TLS 重复取消与监听器关闭错误区分；尚待本次 Rust/Qt 双平台 CI。Windows 首次身份持久化仍在获取精确错误证据，未放宽已有文件权限检查。

Portal 验证将采用固定、隔离的真实 Sway/Portal 测试桌面，解决旧 compositor 缺少所需协议的问题；不计为 GNOME/Plasma 授权验收。仍需完成 Wayland 新帧屏障、物理双设备发送/确认/归档与性能验收。

本轮 [完整应用流水线](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326699)、[Qt/Portal 流水线](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326589)、[聚合 Rust 流水线](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326677) 正在运行；此 Issue 保持开放，所有实施取舍和完成条件继续以 #5 为准。

### @NAMEWTA · 2026-11-25T13:33:16Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7163944484
- 更新 · 2026-11-25T13:33:16Z

补充实施进展（主计划仍为 #5，PR #6）：

adcf6972575c9c5d91380b13417a446d0761a7aa 已接入固定 Sway/libinput 测试桌面修复、Windows 既有 MP3 的共享严格检查修复，以及真实 DEB/AppImage 安装、运行、同包替换/重装、移除和用户配置/媒体保护验证入口。

前轮 1f516bf 的 [Windows/Linux Native aggregate](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326677) 均成功，包括真实 TLS 取消、退出排空与同进程 Qt 控制层。[固定视频样本](https://github.com/NAMEWTA/huhucapture/actions/runs/45620326708) 也已双端成功。完整应用 Linux 与真实 PipeWire 音频步骤仍失败，原始作业仍在生成后续证据，继续修复而不注销失败。

局域网物理双端、GNOME/Plasma、Wayland 新鲜像素、真实音源及发行对应源码仍待验收。安装验证入口尚未实际执行；不将 Xvfb、独立编码器或同包重装当作全部桌面和升级验收。此 Issue 暂不关闭，正式发布仍受 #5 的必要门槛约束。

### @NAMEWTA · 2026-11-25T14:00:21Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7164611014
- 更新 · 2026-11-25T14:00:21Z

按 #5 主计划继续实施，PR #6 新提交 11c6033e51a26cd8dda5a403da239ccd5953fe72，详见 https://github.com/NAMEWTA/huhucapture/pull/6#issuecomment-7164603360 。

实际固定 Sway/Portal 已授权并进入 PipeWire Streaming，首个 SHM buffer 的 data=null 暴露了应用未显式映射 MemFd 的问题。本次使用官方范围算法加只读映射修复，实际 MemFd/POSIX SHM 的字节、范围、释放和 FD 保留测试通过；新 compositor CI 仍待结果。

Linux 完整应用前轮真实音频图 5/6 通过，system case 的时间缺口促成原生 clock/buffer cycle 与精确样本网格修复，未通过补静音规避。LAN 原生聚合 adcf6972 双平台已通过，应用身份新对象与原子信任替换继续重验。真实 GNOME/Plasma、物理音源和双机互传未完成验收，当前不关闭本 Issue。

### @NAMEWTA · 2026-11-25T14:48:05Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7165835082
- 更新 · 2026-11-25T14:48:05Z

按 Issue #5 主计划继续补充 Linux/LAN 实施，关联 Draft PR #6 新提交 `24f94d403acfe82212c955729e6e34de16bce5b4`。

Linux 进度：新增同一次授权 ScreenCast 的真实数据连接刷新，隐藏控件并等待实际旧帧/worker/引用排空后才开始录屏或手动长截图；Portal/GlobalShortcuts 关闭也等待迟到原生引用释放。新增逐像素首帧探针待新 CI。GNOME 无托盘/无全局快捷键的 desktop action 正在实施，未计完成。

上一提交 11c6033 的 [Qt 运行](https://github.com/NAMEWTA/huhucapture/actions/runs/45629021964) 中 Linux Debug/Release 各 75 项与实际固定 Sway/Portal/PipeWire 场景通过；[完整应用运行](https://github.com/NAMEWTA/huhucapture/actions/runs/45629019826) 中 Linux 89 项与 6 种真实隔离 PipeWire 音频图通过，资源计数归零。它不证明 GNOME/Plasma、物理音源或长时同步。DEB 安装后的旧标题探针失败已在新提交修正，安装/重装/卸载整链尚未获得通过结果。

LocalSend 仍使用共享实现与现有校验/归档合同；真实 Windows↔Linux 双机发现、确认、传输/异常恢复/吞吐以及物理桌面验收尚未全部完成。保留本 Issue，不以组件结果代替完成条件。

### @NAMEWTA · 2026-11-25T15:52:22Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7167387554
- 更新 · 2026-11-25T15:52:22Z

关联实施更新：继续以 #5 为唯一主计划，Linux/互传工作纳入 #6；最新提交 `659cc9d7f882e3fd1d92cdb6f2360ed2c31ab735`。

已接入 GNOME 已安装桌面完成动作，复用同一 Qt 宿主、已有单实例 IPC、录屏/长截图停止业务；以真实 GIO 注册与子进程回传验证能力，原失败控制进程不弹窗。实际菜单可达性、Overview 遮挡及无托盘完整采集仍未实机验收。

CI 专用 Portal-wlr 采用固定上游帧/缓冲与调度修复并补齐回调后析构、retry、legacy proxy/add-buffer 错误所有权，保留来源、作者和许可证。不会由此把用户系统 Portal 视为已验证。24f 的首刷新像素失败仍保留，新结果等待 [Qt/Portal CI](https://github.com/NAMEWTA/huhucapture/actions/runs/45649036886)。

[24f 完整应用](https://github.com/NAMEWTA/huhucapture/actions/runs/45637885695) 已通过 Linux 93 项、六种真实 PipeWire 音频图，以及 DEB/AppImage 实际拖选、正常退出、同包重装/移除和原配置媒体字节保护；AppImage 使用免 FUSE 路径。跨版本升级、GNOME/Plasma 实体桌面、混合 DPI/IME、物理音源和真实双设备 LAN 旅程仍未验收。局域网共用既有 LocalSend core/Qt 业务，没有建立平台重复实现；本 Issue 保持开启。

### @NAMEWTA · 2026-11-25T16:55:01Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7168725120
- 更新 · 2026-11-25T16:55:01Z

按 Issue #5 唯一主计划继续实施，关联 PR #6 已更新到 [ba935844](https://github.com/NAMEWTA/huhucapture/commit/ba9358443207b9fa349de2bc0f47cebc0b13aa5c)。

Linux 补充证据：上一轮完整应用 97/97；DEB/AppImage 的首次及同包重装后都完成实际截图拖选、像素检查与正常退出，16 个控制拒绝进程符合无窗口/返回 2；数据保护与移除通过。六种实际隔离 PipeWire 音频图和 GIO 原生注册/变化/子进程 IPC 通过。它们不代表 GNOME/Plasma、实体音源或混合 DPI 已验收。

本次修正 CMake 早期安装树遗漏的锁定 x264，并为受控 Portal 的重协商缓冲替换补上既有重试调度。上一轮 resize 停流后，刷新及 Release 后续探针未执行；新调度仍待实际 CI，不把源码回放当作桌面通过。

[双端原生聚合运行](https://github.com/NAMEWTA/huhucapture/actions/runs/45649036760)已验证同进程 GIF、TLS、传输、归档和排空。P10a 的 Windows↔Linux/Windows↔Windows/Linux↔Linux 实体两端旅程以及 P10b 官方 LocalSend 客户端互操作仍未验收，不能据组件结果关闭本 Issue 或宣传完全互操作。新提交与全部实际结果继续集中关联 PR #6；Issue 保持 open。

### @NAMEWTA · 2026-11-25T17:38:22Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/4#issuecomment-7169789322
- 更新 · 2026-11-25T17:38:22Z

### Linux与局域网补充进度（主计划仍为Issue #5）

当前开发head `ba9358443207b9fa349de2bc0f47cebc0b13aa5c`，关联Draft PR #6；完整结果及未提交候选见 [Issue #5](https://github.com/NAMEWTA/huhucapture/issues/5#issuecomment-7169777697)。

- [完整应用CI](https://github.com/NAMEWTA/huhucapture/actions/runs/45658905169) 的Linux job已成功：97/97、关闭测试的实际产品构建、包内TLS、六种真实隔离PipeWire音频图，以及DEB/AppImage安装、同包重装、截图拖选、正常退出、移除和用户数据保留通过。所有音频场景FD增量为0；不是物理设备或长时同步验收，跨版本升级未执行。
- 原CMake安装树的固定x264缺失已修复；libportal/PipeWire/x264/FFmpeg四个原生材料family与25个实际安装路径完成本阶段绑定。最终linuxdeploy增补系统库及精确APT源码绑定有新的本地候选，但尚未进入本轮CI；全应用对应源码仍未闭合。
- [Qt组件CI](https://github.com/NAMEWTA/huhucapture/actions/runs/45658905033) 中受控Portal实际resize已通过：18个匹配帧、18个lease归还，实际新尺寸得到验证；capture/daemon-loss和共享来源场景亦通过。独立刷新首帧测试在刷新前捕获不到控件像素，因此没有验证替代首帧；新增初始窗口exposure顺序仍待真实CI。
- [原生聚合CI](https://github.com/NAMEWTA/huhucapture/actions/runs/45658905030) Linux成功。Windows接收UI首次选择断言失败，新增真实状态诊断尚未推送；未改超时或断言。本地测试执行到网卡枚举时因AF_NETLINK EPERM失败，不计全测通过。实体Windows/Linux双端发现、授权、传输和长期稳定性仍须实际验收。
- 本地环境变为unavailable，exec-server恢复超时。下一批实现已有本地写入和有限验证，但完整提交快照尚未完成；不在无法读取原文件时推送。现有GitHub原始证据与已提交head保留。

GNOME/Plasma真实授权及菜单可达性、混合DPI/IME、物理音源、完整双端LAN、干净机器、性能与长时间运行均保持未验收；本Issue继续打开。main与正式v0.0.5未改变。

## 附件链接

正文与评论中没有 GitHub 上传附件链接。
