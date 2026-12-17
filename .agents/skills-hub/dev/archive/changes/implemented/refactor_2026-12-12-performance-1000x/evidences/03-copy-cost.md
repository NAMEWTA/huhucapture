# 03 从框选提交到另一进程读完

[任务](../tasks/03-copy-cost.md) · [工作负载](../spec.md) · [复现入口](../../../../../../../../docs/performance.md)

在 [M2](../measurements.md) 的同一生产基准上，将真实桌面选区、归档与独立消费者串在一个请求里。原件在 `temp/dev/2026-12-12-performance-1000x/measures/`。使用 `copy-1080`、`copy-4k`、`notes-50` 和 `scroll-copy`。文字页面由 Qt 绘制，近似噪声由固定 `0x31415926` 的 xorshift32 生成，强制屏幕不透明。外部接收器先核对当次标记，读到字节后先记时再做 SHA-256 与完整解码。应用先结束时继续处理 X11 传输，以两边最晚时刻为终点。

## 独立诊断

Xvfb 4096×2304、100% 缩放。用 `gdb -q -nh -nx -iex 'set auto-load off' --args ./desktop_performance --isolated copy-4k` 启动，设 `set breakpoint pending on`、`set detach-on-fork on`。在 [归档实现](../../../../../../../../src/services/media/MediaArchiveService.cpp) 原版第 400、403 行和下列函数入口设置静默断点，用 `python import time` 及 `python print(time.monotonic_ns())` 记录再继续。按场景独立启动。每个 `diag-<场景>/gdb.log` 留有 TRACE，诊断开销未从计时轮次扣减。

| 场景 | 归档工作者 400→403 ms | 写入到提交入口 ms | PNG 检查到原子提交入口 ms | 提交入口到准备剪贴板 ms |
| --- | ---: | ---: | ---: | ---: |
| 1080p 文字 | 6.57 | 65.77 | 18.44 | 3.63 |
| 4K 高细节 | 18.78 | 1632.54 | 229.96 | 60.34 |
| 50 批注 | 22.91 | 296.96 | 81.47 | 3.67 |
| 长图复制 | 3.54 | 64.54 | 14.42 | 3.08 |

各次从 `archiveImage` 经 `QImageWriter::write` 到 `commitStaged`、`inspectPng`、`commitFileNoReplace` 和 `prepareArchivedImage`，最后 GUI 线程 `SystemClipboard::publish` 与 `finish`，各一次。表中写入段含编码、写暂存与归档流复用，检查段含解码及相邻开销。不能把入口差当成函数独占时间。另存与复制遵循各自的原有持久化。M2 的文件和目录同步顺序保留。批注额外一次 `renderSnapshot` 是计时后的输出对照，没有再次编码。未取得所有分配栈或设备级 I/O 分解。

## 决定所据

一次 3840×2160×4 的逻辑像素量为 33177600 字节。同格式 `convertToFormat` 可能共享，`detach` 保证可写所有权。不能按行号把所有时间当成能省掉的复制。即使移除整个分离阶段，对这条 4K 路径的贡献也远低于 20%。无批注画布免填充不参与直接复制。需要进一步检验的是 PNG 写入，须连同文件大小、完整验证和消费者耗时一起比较。

首轮 3840×2160 未附加调试器的 `07-screen.jsonl` 中，1080p 和 4K 分别 114.8、2006.3 ms，成品 157838、28509775 字节。选区、归档数、同一次 PNG 全字节、尺寸及解码像素均一致。单轮只供查找瓶颈。Windows DIB 兼容性、真实慢盘和满盘故障不能由此推出。

## 组合版复验

协议 3 补入独立读端尺寸与实际 SHA-256，`13-protocol3.jsonl` 在两端对 1080p、4K、三个批注数目、自动长图和历史均通过。不同图像同像素字节数、错误交接路径和空回执的拒收见[组合审查](../review.md#组合实现的两轴审查)。`13-final-app-tests.log` 复跑 `capture_workspace_tests`、`qt_media_archive`、`qt_media_workspace`、`file_commit` 和 `desktop_clipboard_x11` 通过。[读端与回退](13-integrated.md#同目录回退演练) 另覆盖取消及持久化。Windows 原生格式和同机完整时序未验证。无产品复制路径改动。
