# 整体性能 Change 审查

## 研究与计划的审查范围

以 `2f0b7d2b8a185b9d7abab6f5487a3c2a43c89ddb` 为 HEAD、合并基点及产品基准。`git rev-parse --verify HEAD^{commit}`、`git merge-base 2f0b7d2b HEAD` 与 `git log 2f0b7d2b..HEAD --oneline` 确认提交差为空。限定本 Change 执行 `git diff --merge-base 2f0b7d2b --name-status -z --` 和 `git ls-files --others --exclude-standard -z --`。两轴分别读取同一份新增的 [简报](brief.md)、[规格](spec.md)、[研究](breakthrough.md)、[设计](design.md)、[测量](measurements.md)、[计划](plan.md) 和 13 张票。初审清单 `review-initial.sha256` 共 19 项，清单 SHA-256 为 `112f9abcacf24ae3b7bbfa363d3f822892c8c6dcd2dae0d9c4251ea209417853`。排除工作前已存在的 206 项本地改动、原始日志和旧历史。

初审以用户原始研究委托为契约。用户后续授权直接实施，研究记录保留，新增验证、产品实现和工作进度另行核对。没有新界面或原型。以下是初审发现和逐项处置。

## 规范

1. **中等，集成验证不全。** 初稿只在构建或依赖变化时要求 Debug / Release。[验证指南](../../../../../docs/validation.md) 还要求分别验证 Qt Debug / Release 与 Rust。已补到计划和 [13](tasks/13-integrated.md)，同生产目标分列。
2. **轻微，复现参数遗漏。** M5 原记录的 GDB 日志有 `images` 参数，[组件测试](../../../../../tests/qt/editor_component_tests.cpp) 只在目录非空时额外抓图。M5 已写全。
3. **解释风险。** [06](tasks/06-history-cost.md) 核对字节的表述会混淆新截图与历史。按 [历史契约](../../../../../docs/media-history.md) 和 [prepareFile](../../../../../src/services/desktop/SystemClipboard.cpp) 明确历史 PNG 可重编码，核对解码像素及格式。

## 规格

1. **高，隐藏窗没有直接复制按钮。** [录制控制器](../../../../../src/app/RecordingController.cpp) 在已授权来源或无安全位置时隐藏控件，[外部完成动作](../../../../../src/app/DesktopApplication.cpp) 只触发 Save。J6/J7 和 [05](tasks/05-recording-cost.md) 已分开控制窗复制与另存后从历史取回。两者均计到真实交付。
2. **中，读租约可能过度延长。** 按 [桌面集成](../../../../../docs/desktop-integration.md) 和 [独立接收测试](../../../../../tests/qt/desktop_clipboard_tests.cpp) 修正 C5。URI 不阻塞清理。接收结束用于计时，产品不等待外部进程。
3. **低，编辑复现少抓图。** 按实际 GDB 参数修正 M5。未发现其他研究范围扩张。

## 初审结论

规范轴 2 处明确缺口、1 处判断，主要是集成验证。规格轴 3 处，主要是隐藏窗输出。上述内容均已核对依据并修订。检查了票据链接及 23 条直接依赖，无循环。初审仅覆盖方案。M1–M6 不能证明产品已优化、能达千倍或各平台实机稳定。

## 外部驱动实施审查

两名独立审查者对同一产品基准和 `measure-review.sha256` 的 14 个文件复核。清单摘要 `a1ed168493c839d23f792f57184a3271ceca14991452895c8cae50e8a53678b6`。范围为 CMake 测试注册、性能说明和验证入口、滚动夹具及 [测量驱动](../../../../../tests/qt/performance/probe.cpp)。本轮只审驱动，不对产品改动背书。

### 规格轴

| 风险 | 处置 |
| --- | --- |
| 高，重复样本、漏掉整个交互阶段或替换旧回执仍能汇总 | [汇总器](../../../../../tests/qt/performance/compare.py) 逐条复核顺序、跨样本时基、各场景的完整步骤、计时和、桌面身份及收件边界。新版保存每个进程的启动时间，旧结果明确降为筛查。负例见 [单元测试](../../../../../tests/qt/performance/compare_tests.py) |
| 高，相同旧图在真实复制前到达 | 读端先确认唯一哨兵，发布端按单调时钟要求每份回执不得早于本次操作，仍核对字节或像素和文件身份。新版保存批注、历史与 QR 回执 |
| 中，20 次拖动可能全部无效 | [编辑](../../../../../tests/qt/performance/editor.cpp) 每次重新取得活动项，核对目标矩形的四条边 |
| 中，一次性启动接受错误底图 | [桌面](../../../../../tests/qt/performance/desktop.cpp) 核对原生截图、固定非空图案与选区四边。分离图案准备时间，计入进程墙钟 |
| 中，录制只有两帧也能通过 | [录制](../../../../../tests/qt/performance/recording.cpp) 和离线复核均拒绝少于三帧和不完整的源输入。三帧只是静止、滚动、变色三阶段的必要条件，完整节奏、设备和音画证据仍须另验。报告明确只作筛查 |

### 规范轴

已将 [历史](../../../../../tests/qt/performance/history.cpp) 与录制的工作线程改为按值传递路径等数据。补入 [文档地图](../../../../../docs/readme.md) 和 [约定](../../../../../docs/conventions.md)。合并编辑和长图成品的解码、像素、另存和接收核对，并用同一个函数决定历史夹具媒体类型。为独立目标定义 `NOMINMAX`。Windows 实际构建仍缺证。

新协议的 `preflight2.jsonl` 在 X11 上逐版跑通 9 个场景，包括外部读取、首次选区、二维码、完整编辑、历史和短录制。只作功能预检，不能用于性能推断。

在 `receipt-controls.log` 中进一步用原始 JSONL 的内存副本重放五个反例。将 01 的样本复用到余下各轮、将 07 的重叠编辑只保留导出并改写等待和、将 4K 对照回执替换为原版回执、把 GIF 改为仅有两帧、把新协议长图的读完时刻提前到操作前 1 ns 均被拒绝。未改动的 01、07、02 和预检原件分别正常解析 10、1、5 和 1 对。

## 组合实现的两轴审查

两名独立审查者以 `2f0b7d2b` 为共同基准，分别读取规则和规格。合并基点与 HEAD 一致，提交差为空。审查对象为工作区，含未跟踪测试和说明。审前、审后均核对实现清单 `implementation-review.sha256` 的 27 个文件。清单摘要为 `4039f10bb7683a5881b49b4f87cf00fd10d422e79c9a92334097563cc2d439cf`。本节区分该版发现和随后修正。复核者未运行构建或负载。

### 规范

明确问题 3 项，首项会让接收端错接等长但尺寸不同的图。

1. 中等。PNG 读回只核对按行串联的字节。已在[读端](../../../../../tests/qt/performance/probe.cpp)返回宽高，复制及历史同时核对尺寸与像素。[汇总负例](../../../../../tests/qt/performance/compare_tests.py)覆盖相同摘要和错误尺寸。旧记录仍限筛查。
2. 轻微。旧 [Linux 文档](../../../../../docs/linux-pipewire.md) 把单次辅助映射写成生产路径。已区分测试辅助函数与授权缓冲区的池映射。
3. 轻微。测试断言中断时未必释放原生映射。已给[原生测试](../../../../../tests/platform/pipewire_memfd_tests.cpp)加作用域所有权，在成功路径仍检查解除结果。

设计判断 2 项均采纳。普通矩形、椭圆的适用条件归入 `EditorShape::hasBoxPreview`。在[运行说明](../../../../../docs/performance.md)标明 60 秒的 1200 个时点含 1199 次内容推进和末次停止，编码帧另计。

### 规格

**部分完成 2 项。** J8 原来漏验 GIF 和视频封面。真实占位图可被误收，已加[内容核对及反例](evidences/06-history-cost.md#动态封面复验)。任务 13 的多平台、资源和成套数据仍有缺口，详见[组合验证](evidences/13-integrated.md)。未发现无关产品行为扩张。

**实现问题 3 项。** 第一项会在文件先被截短时留下失效页读取风险，优先处理。

1. 高。`READABLE` 直借绕过实际 FD、授权池、撤销与范围检查，兼容映射的对齐绝对端点也可能超出固定库的 32 位运算。已统一前置验证，每次取帧均查长度。兼容映射另查对齐后绝对端点。两项先验证新反例确实失败，再补[实现](../../../../../src/platform/linux/pipewire/PipeWireMemFdMappings.cpp)并复跑真实流。
2. 中。300% 下橡皮起点距旧边框 14 像素，小于 15 像素命中半径。已调整[夹具](../../../../../tests/qt/editor_component_tests.cpp)避开旧框及操作柄，原生桌面检查扩至 300%。
3. 中。汇总器接受只含时刻的空回执。新协议检查尺寸、摘要、字节、二维码、历史和录屏路径。`13-receipt-red.log` 的 11 个负例曾被误收。修正后 `13-receipt-green.log` 5 组测试全过，含全部 11 个反例。

## 冻结版本的独立复核

两名新审查者均按 `git diff --merge-base 2f0b7d2b --name-status -z -- src tests build docs` 及 `git ls-files --others --exclude-standard -z -- src tests build docs` 的最终视图复核。基准、HEAD、合并基点均为 `2f0b7d2b`，基准到 HEAD 的提交差为空。`integration-v7.sha256` 共 27 项，前后 SHA-256 为 `2de217f22c6cdb52eddee6ae960f1fc0926064e52e8a84e701704d70e00fdd97`。范围含所有新增测试及文档，排除用户原有的本地改动和未提交的实验原件，Change 作为契约和证据。复核只读，未运行程序，引用上文的版本与测试。

## 规范

**明确偏差**

1. 中等。[运行说明](../../../../../docs/performance.md) 承诺核对尺寸与配对结果，但图像像素摘要不含宽高。[汇总器](../../../../../tests/qt/performance/compare.py) 对编辑另存和长图另存未核验尺寸，批注仅核对同侧收件。对调两处批注宽高，仍可能被接纳。
2. 中等。说明承诺保留失败记录。若报告缺少平台字段，`check_trace` 会抛出 `KeyError`，`measure` 未捕获，可能在写入失败行之前退出。这两项不符合 `AGENTS.md` 要求维护文档与实际行为一致的规则。
3. 轻微。[Linux 映射说明](../../../../../docs/linux-pipewire.md) 的旧措辞包含所有取帧。空帧、损坏帧或没有可用槽时，会在检查映射之前丢弃。已按实际使用点限定为每次准备读取像素前。
4. [验证指南](../../../../../docs/validation.md) 的双平台集成仍缺真实 Windows 应用与原生入口，已列缺口。

**设计判断**

1. 可能存在数据泥团。[EditorShape](../../../../../src/ui/qt/EditorShape.h) 的三个函数传递相同的视口、比例与 DPI，两个浮点值容易错置。建议合为预览参数。
2. 可能存在重复逻辑。[画布测试](../../../../../tests/qt/editor_component_tests.cpp) 中 `partialPreviews` 和 `scaledPreviews` 各自重放并与整幅结果比对，可以共享重放函数。

未发现新增产品分层、线程所有权或导出契约违规。

## 规格

**部分完成 1 项。** 目前只开始 X11 新进程对照。须补齐正式跨平台、冷热缓存、完整资源和稳定性验收。[连续使用](evidences/13-integrated.md#组合版连续使用) 的重建录制实例单批末轮 RSS 较原版高 94956 KiB。[录制复验](evidences/05-recording-cost.md#独立复核-60-秒归档) 有一次 3.5666 秒帧间隔。不能据这些数据判定原因，也不能排除退化或认定整体千倍。

**范围扩张 0 项。** Wayland 首帧修复已在[任务 13](tasks/13-integrated.md#集成前发现的稳定性阻碍)列明。

**实现问题 2 项。**

1. 中等。跨端只核对像素摘要，漏报 J4 或长图另存的尺寸，以及 J3 同时对调输出和回执宽高，都可能过审。要求核对各自固定尺寸以及两侧实际扩展尺寸。
2. 轻微。合法分段的报告缺少 `platform` 时没有写入失败记录。应保留畸形原件和失败原因。

复核认可上次关于直接借用、映射对齐、动态封面、300% 缩放的修正。未发现新增产品故障。

**本轮计数**　规范 4 项明确偏差及 2 项设计判断，首要问题是尺寸和错误记录与说明不符。规格 1 项未完成、0 项扩张、2 项实现问题，首要缺口是稳定性和整套平台数据。

### 冻结后处理

- 不改变两端生产程序和计时顺序。将 Python 度量层复制到本机 `strict-offline`，先加入负例。[图片检查](../../../../../tests/qt/performance/compare.py) 固定 4K 编辑和长图另存尺寸，批注扩展画布保留实际返回尺寸，按对核对两端的宽高与摘要。畸形返回保留探针标准输出、错误输出和退出码，超时保留已有的部分输出。`red.log` 复现 5 个误收与两个漏记异常，`red-timeout.log` 另复现超时未留输出。`green-final.log` 9 组通过。`replay.log` 的 12 个真实记录变异被拒绝，另有 4 种畸形输出都落入失败行。协议 1、2 的旧检查、协议 3 的功能预检和校准原件均可读取。执行正式配对仍用冻结的原驱动，追加核验独立进行。
- 已限定 Linux 文档中的核验时点。将两处测试图像重放提取为 `replayPreview`，额外检查绘制结束结果。`13-refactor-{app,qt-Debug,qt-Release}-tests.log` 分别通过 8、7、7 项，`13-refactor-native-app-*.log` 九档缩放均通过。生产层三项预览参数传递只在两个相邻类型间使用，现有调用处直接传比例和 DPI，保持接口不变。

## 输出刷新修正的独立复核

以用户指定的阶段提交 `ff0037a8e23ac10c6482e352cc245438012a3087` 为增量基准。两名新审查者分轴独立核对工作区，复核前后均验证 `review-v8-delta.sha256` 的 7 个文件，清单摘要为 `5e7f8f454cb52d3d0d72b09876f956e03019ea84c91d3f9b6b93451f5969dc23`。合并基点和 HEAD 均等于阶段提交，`git log ff0037a..HEAD --oneline` 为空。范围取 `git diff --merge-base ff0037a --name-status -z -- src tests docs build` 与 `git ls-files --others --exclude-standard -z -- src tests docs build`，后者为空。排除原有 206 项本地改动、实验原件和持续更新的 Change 记录。审查者均只做静态核对，测试由实施者另行执行。

### 规范

**明确偏差 1 项。** 中等。[运行说明](../../../../../docs/performance.md) 要求保留失败记录。`compare.py` 原第 232–235 行假设超时后的输出总是字节串。当前 CPython 的 `subprocess.py` 第 558–566、1030–1037、1613–1615、1681–1685 行显示 Windows 终止进程后再次读取管道，`text=True` 可把异常中的部分输出替换为文本。对非空文本调用 `decode` 会在写入原件前再次异常。

**设计判断 1 项。** 两路输出有重复的转换，已统一到 [partial_text](../../../../../tests/qt/performance/compare.py)。没有发现新增的产品分层或编辑契约问题。

### 规格

**部分完成 1 项，范围扩张 0 项，实现问题 1 项。** 仍缺跨平台、冷热层及部分资源和精度检查，现有结果不能证明千倍。实现问题与规范轴指向同一处。`measure` 在处理异常时中断，`run` 无法记录这次尝试，违反[失败计数](spec.md#1-怎样判定整体性能)的要求。未发现刷新修正导致额外的可见行为变化。

### 修正与实测

- `strict-timeout-text-red.log` 以非空中文文本复现 `AttributeError`。修正后 `strict-timeout-text-green.log` 共 9 组通过。`strict-timeout-retention/trial0.jsonl` 至 `trial3.jsonl` 用模拟的超时异常走真实记录路径，文本、字节、空值及末尾截断的 UTF-8 均写成失败行，损坏字符用 U+FFFD 替换。该试验不能代替 Windows 管道原生测试。
- `strict-final-replay.log` 复读协议 1、2、3 的原件，12 个宽高变异全部拒绝，4 个畸形进程输出全部落盘。用补强规则重算上一版主组、小文档的 A/A 与 A/B，逐一比对逐对值、汇总表、次序表和小文档分段表，均相同。中断的第 12 批和超时的第 19 批仍判为不完整。
- 相对审查清单仅更改 [compare.py](../../../../../tests/qt/performance/compare.py) 和 [compare_tests.py](../../../../../tests/qt/performance/compare_tests.py)。复核改后 `review-v8-resolved.sha256` 的 7 项，清单摘要 `2c2d39260328817f4fef915ce5c8e6d3c1e6c1707232f4c0ea9a9bd52ab79617`。产品与测量程序的冻结和实测另见[集成验证](evidences/13-integrated.md#修正后的复验安排)。

## Windows 复核与停止决定

[10 对校准、10 对筛查和 10 对修正后复测](evidences/13-integrated.md#重叠回退修正和复测)发现仅看像素数会遗漏重叠图形裁剪开销。首次候选不保留原样。扩大密集碎片刷新区域后逐对输出相同，三项合计等待下降，单项尾部与全资源仍不能宣告通过。测试修正保留原生桌面、工具栏可见性、真实指针移动与恢复要求。

按规格第 4 节第 6 项与 [07](evidences/07-ceiling.md) 停止同一采样规则下的整体千倍路线。X11 基准整轮中位数对应千倍预算 92.523 ms，两项自动滚动名义等待 5176 ms。恢复此路线需先能在原契约下消除该必要等待，或另立契约重新测量。不得用本次发布代替 13 票未完成的全平台分层和资源验收。
