# Issue #12 · [Bug/性能] 截图确认复制转圈与停顿：消除重复 PNG 编码、异步编辑导出并优化提交反馈

- GitHub · https://github.com/NAMEWTA/huhucapture/issues/12
- ID · `6680090385`
- 作者 · `@NAMEWTA`
- 状态 · `open`
- 创建 · 2026-11-29T14:46:37Z
- 更新 · 2026-11-30T04:13:25Z
- 抓取时间 UTC · 2026-12-01T07:21:09+00:00
- 完整讨论 · 1/1

## 原始正文

## 1. 问题与本次调查结论

用户反馈：**截图后点击确认／复制按钮，鼠标会转一下，整体出现一次明显停顿。**

本 Issue 以缩短“按确认到新截图真正可以粘贴”的时间、消除不必要的等待反馈，并保证界面持续响应为目标。建议按影响核心截图操作的高优先级问题处理。

**已从当前代码确认三个相关机制：**

1. 截图提交一被受理，界面无条件切到 `Qt::WaitCursor`；提交期间保留覆盖桌面的截图窗口、隐藏工具条，直到归档与剪贴板都完成。这可以直接解释“每次确认都转圈、桌面像停住”的外观。
2. 普通截图的裁剪、归档和剪贴板准备已经在后台，但同一次复制会先编码 PNG 归档，再为剪贴板重新编码 PNG。两次编码串行执行，完整校验和文件持久化也位于真实完成的必经路径。
3. **进入编辑器后复制**另有 GUI 线程同步导出：整图复制、形状绘制、批注布局和成图都在设置 busy、提交后台任务之前执行。大图或复杂编辑存在真实的 GUI 阻塞风险。

**证据边界：**以上是固定版本的代码事实；尚未在报告者的实际机器上复现并测得各阶段耗时。因此，不能把全部现象写成“Windows 已判定程序未响应”，也不能给出虚构的卡顿时长、提速比例或“已修复”结论。实施应先补同路径测量，随后落实已经明确的重复工作消除与线程边界修复。

### 版本与环境

| 项目 | 当前已知情况 |
| --- | --- |
| 审计日期 | 2026-11-29 |
| 仓库 | https://github.com/NAMEWTA/huhucapture |
| 代码基线 | [main @ 34af8a1495fa](https://github.com/NAMEWTA/huhucapture/commit/34af8a1495fa70a291bf4cd74f668a03e6f692d1) |
| 最新正式发行版 | [v0.1.0](https://github.com/NAMEWTA/huhucapture/releases/tag/v0.1.0)，查询时与上述 main 指向同一提交 |
| 技术基线 | C++20、Qt 6.12.1；Windows x64 / Linux amd64 |
| 报告者实际安装版本、操作系统 | 尚未提供，不将仓库最新版本等同于报告者安装版本 |
| 待记录场景 | 截图像素尺寸、是否先进入编辑器、批注数量、显示器/DPI、归档目录是否重定向、首次/连续复制、实际时长 |
| 本次验证 | 已完成源码调用链、线程边界、原生发布和既有测试的交叉审查 |
| 未执行项 | 当前调查环境没有项目锁定的 Qt 构建/原生 Windows 桌面条件，未运行产品 GUI、未执行性能基准；不把静态审查作为实机复现 |

**交付状态：可以认领分阶段实施。**主动忙光标、重复编码和编辑器同步导出已有足够代码依据；用户机器上的主导耗时、系统 API 延迟与最终收益由第一阶段采样确认。本 Issue 的发布不代表修复、合并或新版本发布已经完成。

## 2. 复现入口与预期行为

### 原始场景

1. 启动程序，触发截图并框选区域。
2. 点击工具条最后的确认／复制按钮。
3. 观察指针、截图覆盖层、下一次输入响应；随后在接收程序中粘贴。

实际报告：指针短暂转圈，整体出现停顿。

同时核对以下同类入口：

- Enter / Return 确认；
- 选区内左键双击确认；
- 进入编辑器，添加图形、马赛克或范围批注后复制；
- 长截图成图后复制。

[工具条映射与键盘入口](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/ui/qt/CaptureWindow.cpp#L35-L40)、[按钮/Enter 绑定](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/ui/qt/CaptureWindow.cpp#L118-L140)、[双击入口](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/ui/qt/CaptureWindow.cpp#L309-L318)都应沿用同一提交逻辑，不能只修鼠标按钮。

### 预期行为

- 受理操作后立即有稳定反馈，快任务不闪一次系统忙光标。
- 等待期间应用的 GUI 事件循环仍能处理输入、重绘和取消；禁止重复提交同一结果。
- 尽量缩短新图真正可粘贴的时间，同时保留归档、完整批注、像素/透明度、兼容格式及失败恢复。
- 只有归档持久化确认和剪贴板真实发布成功，才发出成功结果并按既有语义结束截图。
- 失败时保留选区或完整编辑内容；已完成的归档不因后续复制失败被删除。

## 3. 当前调用链：必须区分两条路径

### A. 直接框选后确认

| 阶段 | 所在线程/状态 | 已核实工作 |
| --- | --- | --- |
| 请求复制 | GUI | `CaptureSession::request(Action::Clipboard)`，切换到 Submitting 并立即通知界面 |
| 忙态反馈 | GUI | Surface 切 WaitCursor，工具条禁用且隐藏，全屏截图背景保持可见 |
| 提取选区 | CaptureSession 自有 worker | `QImage::copy(sourceRect)`；这里已经异步 |
| 输出协调 | GUI | `DesktopApplication` 调用 `MediaWorkspace::outputImage`，复制分支不提前隐藏截图 |
| 归档与数据准备 | MediaWorkspace 自有 worker | PNG 编码写暂存 → 完整 PNG 解码校验 → 持久化/无覆盖提交 → lease → 再次编码剪贴板 PNG 与生成兼容位图 |
| 系统发布 | GUI | 发布预先准备的数据，获得实际结果 |
| 完成与退出覆盖层 | GUI | 成功才 Closed，失败恢复此前选区 |

关键证据：

- [CaptureSession：受理、后台裁剪、完成状态](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/capture/CaptureSession.cpp#L225-L284)
- [MediaWorkspace：后台执行入口](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/app/MediaWorkspace.cpp#L222-L281)
- [MediaWorkspace：归档后再准备与发布剪贴板](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/app/MediaWorkspace.cpp#L473-L529)

这条路径不应被诊断为“所有保存/压缩都同步执行在 UI 线程”；现有异步架构已经存在。需要优化的是其必经工作的数量、串行延迟、完成反馈和可能的排队时间。

### B. 编辑之后确认

[EditorWindow::requestOutput](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/ui/qt/EditorWindow.cpp#L646-L665)的实际顺序是：

1. GUI 提交输入法内容；
2. 同步调用 `canvas->renderExport(image)`；
3. 成功后才设置 pending token；
4. 才 `setBusy(true)`；
5. 才发出输出请求，进入 A 中的归档/剪贴板阶段。

[EditorCanvas::renderExport](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/ui/qt/EditorCanvas.cpp#L377-L403)明确要求调用线程是控件所属线程，内部包括：

- 结束文本编辑和准备马赛克效果；
- `original_.copy()` 整图复制；
- 遍历活动图形并绘制；
- `QtAnnotationRenderer::makePlan()` 完整备注排版；
- `QtAnnotationRenderer::render()` 分配最终画布并复制/绘制结果。

[QtAnnotationRenderer::render](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/services/rendering/QtAnnotationRenderer.cpp#L402-L438)又会分配目标图像、填充画布、绘制备注并逐行拷贝原图。因此这条路径确实把可能随图像尺寸和编辑复杂度增长的工作留在 GUI 线程，并且发生在忙态反馈之前。

## 4. 原因分析与证据等级

### R1. 显式等待光标 + 提交期间保留截图覆盖层

**已证实。**

[CaptureWindow.cpp](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/ui/qt/CaptureWindow.cpp#L182-L218)：

```cpp
const bool busy = session->stage() == Stage::Submitting;
setCursor(busy ? ::Qt::WaitCursor : ...);
```

该逻辑每次提交都会执行，没有短任务反馈延迟。工具条仅在 Adjusting 显示，Submitting 时隐藏。

[DesktopApplication 的 Clipboard 分支](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/app/DesktopApplication.cpp#L813-L833)没有像 Edit/Pin/Record/History 那样调用 `hideForAction()`；[CaptureWindow::refresh](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/ui/qt/CaptureWindow.cpp#L367-L384)继续显示 Surface，直至 Closed。

**含义：**等待指针及冻结截图背景本身可以由应用主动的交互状态解释；不需要先假定整台机器或事件循环已经卡死。实际完成越慢，这种全屏等待感越明显。

### R2. 同一图片在一条串行链上执行两次 PNG 编码

**已证实；耗时占比待测量。**

第一次：

- [MediaArchiveService::archiveImage](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/services/media/MediaArchiveService.cpp#L351-L373)用 `QImageWriter("png")` 写入暂存。
- 随后 [commitStaged](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/services/media/MediaArchiveService.cpp#L298-L346) 调 [inspectPng](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/services/media/MediaArchiveService.cpp#L117-L174)，读取完整图片、验证结尾与大小，再提交文件。
- Windows [FileCommitter](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/platform/windows/FileCommitter.cpp#L99-L139)执行 `FlushFileBuffers` 及 `MoveFileExW(..., MOVEFILE_WRITE_THROUGH)`。Linux 对应实现有文件/目录同步。

第二次：

- [SystemClipboard::prepareImage](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/services/desktop/SystemClipboard.cpp#L111-L145)转换为 ARGB32、确保拥有像素。
- Windows [prepareClipboardImage / encodeDesktopPng](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/platform/windows/DesktopClipboard.cpp#L70-L162)再用 WIC 编码 PNG，复制编码字节，并生成 DIBV5 和 24 位 DIB。
- Linux 同一函数的非 Windows 分支也会再用 QImageWriter 编码 PNG。

因此可以确定：**新截图复制包含两次 PNG 编码和一次完整归档校验解码**，不是一次轻量剪贴板设置。较大图像会增加这些步骤的工作量，但具体毫秒数、哪一步占主导必须实测。

完整解码、耐久性提交和 DIB 兼容格式有现有契约依据，不应直接全部删掉作为提速方案。

### R3. 编辑导出在 GUI 线程同步执行

**已证实的线程边界问题；是否命中报告者场景待确认。**

适用于“先编辑/标注，再确认复制”；直接框选复制不走这一段。同步整图处理、复杂形状和备注布局可能直接造成消息处理暂停。仅把后续归档放后台无法解决这一段，现有归档本来就在后台。

### 尚未证实的放大因素

| 因素 | 当前依据 | 下一步 |
| --- | --- | --- |
| 媒体 worker 排队 | [媒体池最大 2 线程](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/app/MediaWorkspace.cpp#L141-L147)，与历史/缩略图工作共用 | 记录入队到开始时间；仅在确实占主要时间时调整优先级/排队方式 |
| Documents 重定向、慢磁盘 | 归档在真实完成前同步耐久化；系统 Documents 可能被用户重定向 | 在用户实际目录对比同图；不预先归咎 OneDrive、杀毒或磁盘 |
| 原生剪贴板 API 延迟 | Windows 最终交接位于 GUI 线程 | 分别测 Open/Empty/Set/Close 与 GUI 心跳；系统调用无循环不代表所有环境都恒定很快 |
| 高像素量、复杂注释与内存压力 | 多个整图/兼容格式数据是实际工作 | 同内容同尺寸测量阶段耗时、峰值内存，避免只用纯色小图 |

### 已排除的错误描述

- 不能笼统声称“截图归档和 PNG 压缩全在 UI 线程”。
- [Windows 发布函数](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/platform/windows/DesktopClipboard.cpp#L219-L241)没有应用层 sleep、无限轮询或占用重试；OpenClipboard 失败即返回 Busy。不能把它写成发现了一个固定等待循环。
- WIC 使用 `CLSCTX_INPROC_SERVER`；本链路没有发现每次复制启动外部编码进程。
- 服务析构中的 `waitForDone/waitForFinished` 是退出生命周期兜底，未发现普通确认操作每次都销毁这些服务；不能直接据此判定本次卡顿根因。
- 当前发布的是已准备的非空 HGLOBAL，不是已经实现了延迟渲染。改变为延迟渲染会引入新生命周期与粘贴时延问题，本次不作为默认修复。

## 5. 修复原则

按项目 [AGENTS](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/AGENTS.md)、[架构](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/docs/architecture.md)、[媒体历史](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/docs/media-history.md#L57-L85)、[验证](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/docs/validation.md#L114-L128)执行：

1. 复用现有 MediaWorkspace、MediaArchiveService、SystemClipboard、FileCommitter 和有界任务机制；不增加第二套归档路径。
2. UI、输入法、配置与翻译留在 GUI；后台只拿独立数据和明确的任务/生命周期标识。
3. 保留原始尺寸、alpha、范围批注完整文本、编号与配色、撤销/重做、所有复制入口。
4. 保留归档的完整校验、独占命名、无覆盖提交和真实 durable 结果。
5. 成功状态、取消状态与部分失败分开；关闭窗口不等于工作已完成。
6. 不通过降低图像分辨率、丢失透明度、删除兼容格式、取消持久化或先报成功来换取表面速度。
7. 不为本问题升级整个 Qt、引入外部常驻进程或迁移架构。

## 6. 详细解决方案

### S1. 同一输出快照只编码一次 PNG，并供归档与剪贴板复用

优先修复确定存在的重复工作。

建议在媒体/渲染服务边界增加一个**拟新增的内部准备结果**（名称可按实现调整，例如 `PreparedImageOutput`），表达：

- 完成图像的不可变、有所有权的像素快照；
- 与这份图像一一对应的 PNG 字节；
- 尺寸、格式、像素/编码字节预算及必要的颜色信息；
- 取消标识与当前输出 token 的关联。

推荐流转：

1. worker 取得最终图像，校验尺寸和内存预算。
2. 只编码一次 PNG。
3. MediaArchiveService 将相同字节写入自身拥有的暂存，执行现有完整校验和无覆盖耐久提交。
4. 成功后构造系统剪贴板数据：Windows 复用同一 PNG 字节，同时从对应像素生成 DIBV5/DIB；Linux MIME 使用同一 PNG 字节与图像快照。
5. GUI 只负责真实的系统剪贴板发布和结果反馈。

具体约束：

- 这是内部可信生成结果，不是允许任意调用者提交“自称已验证”的 PNG；不得绕开外部导入、网络接收、历史文件读取的完整验证。
- 编码字节与像素必须来自同一个快照，不能用旧 PNG 搭配新批注图。
- 基础实现可暂时保留完整解码验证；先消除第二次编码，后续是否减少其他校验必须另有等价正确性证据。
- 内存有界。PNG、ARGB32、DIBV5/DIB、解码校验缓冲和并发任务要纳入实际峰值预算；不把复制到内存后的所有数据都长期保留。现有 maximumImageBytes/queuedBytes 主要约束图像数据，并非已经完整计入所有副本的总峰值；新方案要明确总预算，且不能静默降低原先支持的合法图像尺寸。必要时选择有界暂存/稳定文件字节复用；确实超预算则明确失败并保留编辑。
- 如果选用“归档写出时保留编码字节”的实现，确保完整写入/取消/错误语义与当前暂存一致；如读取已归档文件复用字节，也必须在 worker 内按稳定文件身份读取，并测清新增读 I/O。优先一次准备并复用，避免新增全图重解码。
- 保留 `prepareImage` 对外部借用像素的所有权保护。不能直接删除 `detach()` 而把即将复用的抓屏缓冲交给异步任务。
- 保留 Windows PNG、CF_DIBV5、CF_DIB 与 Linux 现有 MIME；透明度/色彩兼容通过像素结果核对，不能只比文件大小。
- 独立使用剪贴板服务的调用者仍应有清楚的准备入口；不要为这次新截图优化强制所有历史/文本/文件复制采用新流程。

可确定的验收收益是**一次输出的 PNG 编码次数由 2 次变成 1 次**；实际延迟和内存收益以同机结果为准。

### S2. 编辑器改为“GUI 提交输入与快照 → 后台合成 → 原有输出流水线”

不能直接把 `canvas->renderExport()` 原样放入 QtConcurrent。它访问 QWidget、活动编辑文档、字体/翻译与可变形状，且有线程检查。

建议：

1. 在 GUI 提交输入法、完成当前文本输入，并同步建立 pending token/禁止重复提交。
2. 提取不可变导出快照：原图所有权、活动形状的几何与像素样式、顺序、完整文字/批注、字体值、翻译后的标题/空备注占位、导出预算和图像元数据。
3. 复用标准库编辑模型；不要让 worker 捕获 `EditorCanvas*`、活动文档指针、可变 UI shape 或 QTextEdit。
4. worker 基于快照准备效果、绘制形状、生成备注计划和最终成图。
5. 后台结果按 token/generation 回 GUI，再进入既有 MediaWorkspace 输出；旧任务不能关闭新编辑器或覆盖新的操作。
6. 失败/取消恢复可编辑状态，保留内容和选择；退出停止任务并正确回收资源。

特别注意：

- [EditorShape](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/ui/qt/EditorShape.h)不可拷贝，内部持有 QTextLayout 等显示资源；应抽出可复制的数据，不复制 GUI 对象。
- [makePlan](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/services/rendering/QtAnnotationRenderer.cpp#L275-L310)记录创建线程；[render](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/services/rendering/QtAnnotationRenderer.cpp#L402-L409)校验含备注计划的线程。因此 **makePlan、render 以及 Plan/QTextLayout 的销毁均须在同一 worker 内完成**，只将最终 QImage/错误值返回 GUI；不能 UI 生成 Plan 后跨线程直接使用，也不能把 Plan 放进跨线程 future 结果并让 GUI 释放。
- 不用生产点击回调中的 `processEvents()`、嵌套事件循环或忙等掩盖耗时。
- 新的服务源文件如有必要需注册 CMake；服务依赖方向保持清晰，避免为了迁移把 UI 控件依赖反向引入媒体服务。

### S3. 优化忙态反馈，先保留真实完成才退截图的契约

本次最小范围首修建议：

- 提交受理立即禁止重复输入，并保持轻量、稳定的已受理状态；不无条件切换整个截图 Surface 到 WaitCursor。
- 对短任务延迟显示“正在复制”反馈，成功更快返回时取消反馈定时器，避免转圈和提示闪烁。可先以 **150 ms 作为待验证的反馈延迟初值**，它不是现有实测数据，也不人为拖延任务完成。该规则同时覆盖 CaptureWindow 当前的 capture.preparing 提示和 EditorCanvas 的 BusyCursor，避免只去掉 WaitCursor 后仍有文字/编辑器指针闪烁。
- 较长任务使用已有状态区域/局部提示，不用系统忙光标替代真实进度，不增加确认弹窗。优先复用现有本地化文案；若增加状态键，同步嵌入与外部翻译，保持 Lang 文件的 UTF-16 BOM 约定。
- 用 token 校验反馈定时器，完成/失败/取消后不可重新显示旧任务的 busy 状态。
- 编辑器同步冻结输入与复杂成图分开：输入冻结可以立即执行，合成必须离开 GUI。
- 成功反馈与关闭依然等待真实 clipboard-ready 和 durable archive，不仅凭 worker 已启动。

**本 Issue 的默认修复不提前报成功、不在剪贴板未就绪时无提示退出截图。**若基线测量后确需提前退覆盖层，应先在同一 Issue 补充明确的 pending/恢复交互并验证：

- 只隐藏 Surface，保留 CaptureSession snapshot、token、origin 和正在执行的任务；
- 不调用 `complete(Completed)` 伪造成功；销毁 origin 会触发现有取消路径；
- 失败能恢复原选区/编辑内容，取消后无迟到发布；
- 处理“用户看见桌面就立即 Ctrl+V，却粘到上一张图”的竞态；
- 分别记录 overlay-hidden 与 clipboard-ready，不能把前者提前作为真实复制变快的证据。

### S4. 保留系统剪贴板的线程与生命周期边界

[SystemClipboard::publish](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/services/desktop/SystemClipboard.cpp#L268-L297)要求 GUI 线程，并依赖有效的窗口/Qt 所有权；Windows [publishPrepared](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/src/services/desktop/SystemClipboard.cpp#L397-L443)使用有效 HWND。

- 继续 worker 准备重数据、GUI 发布已准备的数据。
- 对 OpenClipboard / EmptyClipboard / 各 SetClipboardData / CloseClipboard 分别观测，确有原生 API 瓶颈再针对性处理。
- 本次不因假设引入无限重试、线程 Sleep 或迟延渲染。
- 取消不能强制结束正在使用图像/句柄的线程。可在阶段之间增加 stop 检查，保证回执一次、资源正确释放。

### S5. 只根据排队数据决定额外调度调整

先保留现有有界池。测得复制被缩略图等任务显著拖延时，再以最小改动安排用户输出优先级或隔离有界队列；不要无条件扩大线程数或再建无限池。历史刷新和缩略图不成为成功回执的必经串行工作，不在 GUI 同步扫描目录。

## 7. 实施计划与产出

| 阶段 | 任务 | 产出/完成条件 |
| --- | --- | --- |
| P0 基线与复现 | 核对报告者版本/系统；对直接复制、编辑后复制建立阶段计时和 GUI 心跳；取得同机基线 | 确认命中路径，列出各阶段耗时、主导因素、输入与环境；不阻塞已确认的结构修复设计 |
| P1 单次 PNG 准备 | 实现归档与剪贴板共享编码结果，改 Windows/Linux 准备入口，保留验证和格式 | 编码次数为 1；最终像素、alpha、批注与原先一致；失败仍保留数据 |
| P2 编辑后台合成 | 增加不可变快照，迁移绘制/布局；沿用 token、取消和回执 | GUI 不再同步完成整图导出；worker 不访问可变 UI；失败/取消/旧回调用例通过 |
| P3 提交反馈 | 去除每次提交的立即全屏忙光标，加入有 token 的延迟局部反馈 | 快任务无忙光标闪烁；慢任务有状态；成功语义与立即粘贴正确 |
| P4 实机与回归 | 相同输入对照；重复点击、取消、写盘失败、剪贴板竞争、跨进程粘贴、资源回收 | 真实性能前后报告与功能证据；若仍有明显延迟按 P0 的阶段数据继续定位 |
| P5 收尾 | 更新涉及的媒体/验证/架构文档与变更说明 | 描述实际新行为，删除临时观测或将必要探针留在测试目标；不向产品引入测试后门 |

P1 与 P2 可在先约定图像准备接口后并行；P3 对齐相同输出 token/状态。第一轮不把整个历史、录屏、传输与更新模块扩展成无关重构。

## 8. 测量方案

### 同一操作 ID 的阶段事件

使用单调时钟；诊断采样与最终计时分开。采样必须在点击发生前启动，避免漏掉最早的同步 renderExport。

| 事件/指标 | 用途 |
| --- | --- |
| request_received → first_feedback | 受理状态/禁止重复提交的可见反馈；与 150 ms 后才出现的等待提示区分，检查是否点击后先静默计算 |
| crop/snapshot start/end | 区分直接裁剪与编辑快照 |
| render start/end | 确认编辑导出的线程及实际成本 |
| enqueue → worker_start | 识别线程池排队 |
| png_encode start/end + count | 量化重复编码消除 |
| archive_write / inspect / flush / commit | 区分压缩、校验、磁盘与耐久化成本 |
| clipboard_prepare start/end | 区分 PNG 复用、格式转换、DIB 分配 |
| native_publish 各 API / platform receipt | 识别 OS 调用或系统回执延迟 |
| clipboard_ready / external_read_verified | 确认新图已发布，并由独立进程读到正确结果 |
| overlay_hidden / final_receipt | 核对 UI 退场与成功结果的顺序 |
| GUI heartbeat delay / 实际输入回执 | 区分视觉等待和主线程真正暂停 |
| 峰值内存、句柄、线程 | 防止以更大的常驻副本和泄漏换速度 |

Windows 可用 WPR/WPA/ETW 辅助定位 CPU 或文件 I/O；Linux 用同路径阶段计时及所支持桌面的采样。只报告实际采到的证据，不把平台工具名称当已经运行过。

### 固定负载

- 小区域、1920×1080、3840×2160；预算内跨屏大图与长图。
- 纯色/普通文本界面/照片或固定种子高熵图，避免仅测极易压缩的空白图。
- 无编辑；多个图形；1/10/50 条范围批注，含中文长文、换行和 URL；马赛克/文字/擦除。
- 默认本地 Documents；报告者确有重定向时补相同目录。
- 历史窗口关闭/打开，首轮与热运行分开。
- 直接按钮、Enter、双击和编辑器输出全部覆盖。

按项目规范同机、同构建配置、同图、同目录、同接收程序对比，每版至少三次并报告中位数及异常；若报告 p95，建议每个代表场景 **30 次以上**并公开样本数量和范围。这只是拟定测量方案，当前没有基线数字。

### 性能验收

确定性门槛：

- 新截图一次成功输出最多进行一次 PNG 编码。
- UI 线程不执行 PNG 编码、全图归档校验、文件同步，以及编辑器的完整图像绘制/备注排版。
- 快任务不会经历可见的无条件 WaitCursor/BusyCursor 闪烁。
- 点击到正确新图可粘贴的中位数/尾延迟在同机场景中有可重复改善，不以变化小于自然波动的结果声称提速。
- GUI 心跳与原始输入路径证明持续响应；整体复制时延与遮罩退出时延分别报告。
- 峰值内存不因复用设计越过现有预算，连续操作后资源能回收。

建议在 P0 选定参考设备后固化“点击回调/首次反馈不超过 50 ms、GUI 心跳额外延迟不超过 50 ms”的工程目标；这两项是**待参考环境验证的目标**，不是已达成结果，也不是对任意硬件的保证。clipboard-ready 预算应依据真实负载、原有基线及测量波动在同一记录中确定，不能凭空承诺所有 4K 图都在某个固定毫秒内完成。

## 9. 功能、并发与失败验收

- [ ] 按钮、Enter、双击都只受理一次；快速重复输入只生成一份本次归档和一次发布。
- [ ] 复制成功时独立接收程序读到新图；PNG/DIBV5/DIB 或 Linux MIME 的尺寸、像素、alpha 与完整批注符合既有契约。
- [ ] 图片提交后不修改其内容；后台不持有即将复用的抓屏外部缓冲。
- [ ] 归档失败/磁盘满/不可写时保留选区或完整编辑状态，不报已复制。
- [ ] 归档成功但剪贴板被占用/发布部分失败时保留归档与恢复入口，提示真实结果；重试路径不丢图。
- [ ] 归档 durable 不确定按现有语义处理，保留已发布文件，不冒充完全成功。
- [ ] 输入法未提交文字、空备注占位、长备注、多列备注、稳定编号和颜色全部完整。
- [ ] 无形状/无批注的快路径也保留正确的格式、色彩与 DPR 语义；不能为了少拷贝直接返回借用缓冲。
- [ ] 取消/关闭/退出期间只回执一次；旧 token 不改新状态。取消在实际发布前生效时不再发布；若已完成系统交接，按真实提交阶段回执，不假装能够撤回，不清空或回收已移交给系统的数据，也不覆盖用户之后的新剪贴板内容。
- [ ] 延迟提示定时器在完成/取消/失败后失效，不闪回 busy。
- [ ] Windows 真正的跨进程 PNG/DIB 接收通过；Linux 在受支持的 X11/Wayland 环境验证正常粘贴和所有权寿命。
- [ ] 50 次连续截图后内存、线程与句柄无持续增长；取消后无悬空回调。
- [ ] 性能报告同时包含“直接截图”与“编辑后复制”，不以一条快路径代表全部场景。

## 10. 现有测试缺口与建议落点

现有测试保护了正确性与生命周期，但没有建立此次体验的性能门槛：

| 现有测试 | 观察到的测试规模/行为 | 本次需补足 |
| --- | --- | --- |
| [capture_workspace_tests](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/tests/qt/capture_workspace_tests.cpp#L190-L218) | 60×40 选区，允许等待到 15 s 后核对最终归档/剪贴板 | 真实确认路径的阶段时延、光标与 GUI 连续响应 |
| [media_workspace_tests](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/tests/qt/media_workspace_tests.cpp#L154-L179)、[复制断言](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/tests/qt/media_workspace_tests.cpp#L254-L267) | 80×60 图片，最终回执等待上限 20 s | 单次编码、真实就绪时间、复用数据一致性与预算 |
| [editor_component_tests](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/tests/qt/editor_component_tests.cpp#L358-L390) | pending、失败保持编辑、成功后关闭 | 不可变快照、同步受理耗时、取消/过期渲染结果 |
| [desktop_clipboard_tests](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/tests/qt/desktop_clipboard_tests.cpp#L59-L71) | 代表图像 17×9，重点在格式/alpha/所有权 | 大图 PNG 复用与兼容格式正确性；原生发布阶段计时 |
| [system_clipboard_shutdown_tests](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/tests/qt/system_clipboard_shutdown_tests.cpp) | 取消、回执与关闭 | 复用缓冲和渲染任务引入后的生命周期不回退 |

这些 15/20 秒等待上限是测试超时容忍，**不是产品已经承诺/达成的性能指标**。

优先扩展现有测试，必要时新增独立性能 probe；不要把依赖硬件的 p95 阈值硬塞进通用单元测试造成偶发失败。确定性工作量/线程边界测试与原生设备性能基准分别维护。

已存在的相关目标包括：

`qt_annotation_render`、`qt_editor_components`、`qt_media_workspace`、`qt_capture_session`、`qt_capture_window`、`capture_workspace_tests`、`desktop_clipboard_windows` / `desktop_clipboard_x11`、`system_clipboard_shutdown_tests`。

在已按项目 CI 恢复锁定依赖的环境执行。下面是**待实施时执行的命令，本次未运行**：

```sh
cmake --preset core
cmake --build --preset core --parallel 2
ctest --preset core

cmake --preset qt-application-linux
cmake --build --preset qt-application-linux --parallel 2
ctest --preset qt-application-linux --output-on-failure
```

Windows 在对应 MSVC v143 / Qt SDK 环境：

```powershell
cmake --preset qt-application-windows
cmake --build --preset qt-application-windows --parallel 2
ctest --preset qt-application-windows --output-on-failure
```

如调整构建/依赖，依规范补 Debug 和 Release；Qt 组件、完整应用、真实桌面/接收程序的证据不能互相替代。以仓库 [building.md](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/docs/building.md)、[测试注册](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/build/cmake/tests.cmake)、[应用目标](https://github.com/NAMEWTA/huhucapture/blob/34af8a1495fa70a291bf4cd74f668a03e6f692d1/build/cmake/qt-application.cmake)为准。

## 11. 官方参考与复用范围

查阅日期：2026-11-29。优先复用本项目已有实现；以下官方材料用于线程/API 边界核对，不引入新的产品依赖。

| 官方来源 | 本 Issue 的具体用途 |
| --- | --- |
| https://doc.qt.io/qt-6/threads-qobject.html | QWidget 属于主线程；worker 计算后通过事件/信号回 GUI |
| https://doc.qt.io/qt-6/threads-modules.html#painting-in-threads | 在独立 QImage 上后台绘制；不能并发绘制同一个设备 |
| https://doc.qt.io/qt-6/threads-modules.html#threads-and-implicitly-shared-classes | QImage 值传递与所有权；隐式共享不等于同一可变对象可并发修改 |
| https://doc.qt.io/qt-6/qcoreapplication.html#processEvents | 不用 processEvents 循环替代正确的后台任务边界 |
| https://doc.qt.io/qt-6/qt.html#CursorShape-enum | WaitCursor 是应用可主动选择的指针，不等同于操作系统检测到无响应 |
| https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-openclipboard | 其他窗口打开剪贴板时失败；本地实现没有无限等待 |
| https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setclipboarddata | HGLOBAL 所有权转移；延迟渲染有额外消息/寿命要求 |

## 12. 完成定义

本 Issue 在以下事实均具备后再关闭：

- 根因链与报告者实际入口得到复核，保留可重跑的测量条件。
- 一次 PNG 准备复用、编辑导出后台化、忙态反馈修复完成，未牺牲归档/剪贴板正确性。
- 同机证据证明实际 clipboard-ready 与界面响应改善；仅删掉转圈或提前隐藏窗口不算完成。
- 本节功能/生命周期回归和受影响平台验证有真实记录；未测平台/场景如实列出。
- 文档描述实际实现，修复提交/PR和验证结果关联到本 Issue。


## 原始讨论

### @NAMEWTA · 2026-11-30T04:13:25Z

- 来源 · https://github.com/NAMEWTA/huhucapture/issues/12#issuecomment-7268578816
- 更新 · 2026-11-30T04:13:25Z

## 实施记录（2026-11-30）

已将代码与回归测试直接快进推送到 `main`：
- [`bb6ce0a`](https://github.com/NAMEWTA/huhucapture/commit/bb6ce0a8cebd6c09289cd36671f4e0b9798fb9d4)：新截图归档/剪贴板共用一次 PNG 编码，编辑器导出使用不可变快照和既有有界后台工作线程，取消立即等待光标、延迟局部进度提示。
- [`7cd7d49`](https://github.com/NAMEWTA/huhucapture/commit/7cd7d49aacc1c7cc88b3355e49d973eb192c35be)：编码字节直接同时写入归档暂存文件和有界缓冲，补充实际剪贴板接收、异步另存为、取消、重复提交及截图反馈回归测试。

保留归档完整校验、持久化提交、真实剪贴板成功回执、Windows DIB/DIBV5/PNG 与 Linux 图像/PNG 兼容路径。不调整 CI 检查门槛。

当前 [Qt migration validation](https://github.com/NAMEWTA/huhucapture/actions/runs/46351517251) 的 shared-contracts 已成功，Windows/Linux Qt 验证仍运行中；[Native aggregate](https://github.com/NAMEWTA/huhucapture/actions/runs/46351517379)、[Video inspection](https://github.com/NAMEWTA/huhucapture/actions/runs/46351517555)、[Complete package](https://github.com/NAMEWTA/huhucapture/actions/runs/46351517388) 尚未结束。当前尚无本次提交的新失败步骤，但不能据此判定全部通过。

本 Issue 暂保持打开：仍需完整 CI 结果，以及同机实际截图/编辑后复制的耗时、尾延迟、GUI 响应和峰值内存对照数据。当前未执行本地原生 Qt 构建，不将源码层面的优化等同于已实测的性能提升。

## 附件链接

正文与评论中没有 GitHub 上传附件链接。
