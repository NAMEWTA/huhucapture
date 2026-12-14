# 用户行为与验收边界

基线是 `b66f3a450b15c22ae030a0a207b420609406d2a7`。候选使用当前工作树，同机安装项目要求的 Qt 6.12.1 MSVC2022_64 和 v143 编译器。核心、原生组件、已发布包与候选整机分别记账。[项目分层验证](../../../../../../../../docs/validation.md)

| 入口 | 本轮实际结果 | 可直接复核的行为 |
| --- | --- | --- |
| Windows 核心预设 | 基线与最终候选各 45/45。最终回跑 49.18 s | 核心几何与编辑历史、像素尺寸、长图、帧队列、时间、媒体名、版本及源材料等已注册检查。 |
| Windows Qt 与共享模型 | 候选 Debug 7/7、Release 7/7；基线 Release 原生编辑器组件通过 | 马赛克、长图匹配/累计/状态、历史、编辑文档与编辑器窗口。后者运行九种工具、指针拖动与失焦、透明内部、缩放、原图擦除、备注/文本输入和异步成功/失败/取消。 |
| Windows Qt 相邻服务 | 额外 Release 9/9，39.93 s | 滚动进度、图像契约、批注渲染、媒体工作区、编辑首选项、设置保留、二维码、录制会话及媒体归档。 |
| Windows 完整应用 | 基线及候选均用 `qt-application-windows` 构建真实 `huhucapture.exe` 和滚动测试。两端的正常/不可用长图各 2/2。候选的应用生命周期、传输服务 2/2，选区放置 1/1 | 原生 Win32 滚轮、真实窗口抓取、选区、取消后重试另存、归档和最后一张图逐像素对照。传输以测试中的服务端为对端；放置测试观察到的坐标详见 [06](06-selection-placement.md)。 |
| 编辑器实际输出 | 基线与候选 Release 生成相同的 15 个 PNG，按文件名集合及每个文件 SHA256 全量比较，15/15 相同 | 九种工具的画布；批注面板 240、340 宽；完整长备注；橡皮擦恢复；文字输入/样式；整窗。两版使用同一台桌面、字体及 Qt。 |
| Windows 分发脚本 | `python tests/package_metadata_tests.py -v` 报告 14 项，其中 10 通过、4 按宿主或工具条件跳过 | 覆盖本次的成员重复、CRC、哈希、空文件。相同载荷 ZIP 用 Python 和 .NET 再解包逐文件核对。[实际包](03-distribution.md) |
| Windows / Linux 安装生命周期 | 四个原始 v0.0.1 包通过长度及 SHA256 核对。Windows 已生成实际开发 ZIP 和 setup。Windows ZIP 已实际解包、覆盖、运行、移除并检查用户文件 | 原件与开发包的 SDK 部署清单不同。正式工作流以同源安装、解包、重装、卸载和 About 为自身验收口径。[四种包的起点](01-baseline.md) · [开发包](03-distribution.md) |
| Linux 原生、跨平台设备和网络 | 本机没有 WSL 发行版。Linux X11/Wayland、Portal/PipeWire、真实多屏混合 DPI/IME、麦克风切换、双机 LocalSend 仍待实测 | 各项均有固定入口及可观察的失败条件。[项目走查](../inventory.md) · [待证的性质](../invariants.md) |

两版导出目录分别在仓库根 `temp/dev/2026-12-01-project-efficiency/qt-base-build/editor-render/Release` 和 `artifacts/cmake/qt-validation/editor-render/Release`。其中 `tool.mosaic.png` 的 SHA256 是 `06bfd9a2aa7781650f3f16d70d72eeb571b57f5426cfd37b67381a07b7d911e7`，`complete-notes.png` 为 `eb4aee1fc45f190b8bdedafa01fac90c364bd5c0803fb1265eb98c9ae949710a`。

## 重跑

从 Windows 仓库根执行，保持两个构建的 Qt、字体、显示比例一致。基线来源为该提交的 `git archive`，在其独立构建目录执行相同的 Release 编辑器目标与 CTest。

```powershell
cmake --preset core
cmake --build --preset core --parallel 2
ctest --preset core -j 2
$qt = (Resolve-Path 'temp/dev/2026-12-01-project-efficiency/qt/6.12.1/msvc2022_64').Path
$env:PATH = (Join-Path $qt 'bin') + ';' + $env:PATH
cmake -S . -B artifacts/cmake/qt-validation -G 'Visual Studio 17 2022' -A x64 -T v143 -DHUHUCAPTURE_QT_VALIDATION=ON "-DCMAKE_PREFIX_PATH=$qt"
$targets = @('qt_editor_components','scroll_capture_model','scroll_stitch','scroll_accumulator','mosaic_pixels','history','editor_document')
foreach ($configuration in @('Debug','Release')) {
    cmake --build artifacts/cmake/qt-validation --config $configuration --parallel 2 --target $targets
    if ($LASTEXITCODE) { throw 'build failed' }
    ctest --test-dir artifacts/cmake/qt-validation -C $configuration --output-on-failure --no-tests=error -R "^($($targets -join '|'))$"
    if ($LASTEXITCODE) { throw 'test failed' }
}
```

逐名比较两个相同输入产生的导出集，集合和任一文件摘要不同均失败。

```python
from hashlib import sha256
from pathlib import Path

def png_inventory(path):
    return {file.name: sha256(file.read_bytes()).hexdigest() for file in Path(path).glob("*.png")}

old = png_inventory("temp/dev/2026-12-01-project-efficiency/qt-base-build/editor-render/Release")
new = png_inventory("artifacts/cmake/qt-validation/editor-render/Release")
assert len(old) == 15 and new == old
```

## 完整 Windows 应用

Rust 使用锁定的 1.97.1 与 `Cargo.lock`，运行 `python scripts/build-native-rust.py` 产出 LocalSend/gifski 共用的动态 CRT 静态库，核对摘要后再链接。FFmpeg 9.0.2 使用锁定提交与补丁，按 Debug/Release 各重建四个 inspection DLL。宿主的 v143 仅有中文编译器消息，项目的 FFmpeg 配置探测在该环境误判编译器。开发验证在 Change 临时目录补入微软目录中校验过的同版本英文消息、ATL 头与 x64 库；cl、link、c1、c2 与安装版本逐文件相同。两份源码使用同一工具、SDK、Rust 库及 FFmpeg 收据。此开发构建的来源边界与正式聚合包分列。

```powershell
$task = (Resolve-Path 'temp/dev/2026-12-01-project-efficiency').Path
$video = (Resolve-Path '.deps/video-inspection-english/build-info.json').Path
$env:PATH = (Join-Path $qt 'bin') + ';' + (Resolve-Path '.deps/video-inspection-english/install/Release/bin').Path + ';' + $env:PATH
cmake --preset qt-application-windows "-DCMAKE_PREFIX_PATH=$qt" "-DHUHUCAPTURE_WINDOWS_VIDEO_METADATA=$video"
cmake --build --preset qt-application-windows --parallel 2 --target huhucapture scroll_capture_tests qt_application_lifecycle qt_capture_placement qt_transfer_service
ctest --preset qt-application-windows --output-on-failure --no-tests=error -R '^(scroll_capture_tests|scroll_capture_unavailable|qt_application_lifecycle|qt_capture_placement|qt_transfer_service)$'
```

其中 `qt_application_lifecycle` 和 `qt_transfer_service` 检查本地应用与服务实际运行，分别保存应用启动/退出及传输结果。单次 CTest 含构建初次启动、Qt 窗口显示、系统滚轮等待、测试页面、保存/取消、PNG 读回、关闭，不能从首轮 CTest 时间推出产品速度。重复比较使用同一桌面，两版串行交错。[整段长图比较程序](../bench/native_scroll.py)

### 产品进程启动至可见选区

直接运行以上两份 `huhucapture.exe --auto-quit --portable-dir=<新目录>`，每次创建独立配置。由外部进程检查目标 PID 的主窗口已可见、标题为产品名且覆盖所在显示器，再采样工作集与私有提交，关闭本次窗口并确认产品正常退出。轮询请求间隔为 5 ms，系统实际调度可更粗。磁盘缓存未清空，口径为独立进程启动到框选窗口可见，不含后续拖动与绘制反馈。[启动采样程序](../bench/startup.ps1)

| 五组交错观测 | 基线 | 候选 |
| --- | ---: | ---: |
| 窗口可见耗时，各轮 ms | 293.56 / 124.47 / 104.26 / 115.20 / 113.83 | 253.33 / 114.19 / 113.95 / 110.19 / 101.69 |
| 可见耗时中位数 | 115.20 ms | 113.95 ms |
| 该时点工作集中位数 | 58,679,296 B | 56,598,528 B |
| 该时点私有提交中位数 | 18,829,312 B | 18,538,496 B |

五对均正常退出。启动中位耗时差约 1%，该时点工作集差 −3.5%、私有提交差 −1.5%。两组分布重叠，不能将这些差异归因于本轮改动，启动场景未达第一阶段目标。

```powershell
& .agents/dev/archive/changes/implemented/refactor_2026-12-01-project-efficiency/bench/startup.ps1 -Baseline "$task/app-base-build/RelWithDebInfo/huhucapture.exe" -Candidate 'artifacts/cmake/application-windows/RelWithDebInfo/huhucapture.exe' -Output "$task/startup-recheck.json"
```

### 完整桌面长图与取消重试

五对交错比较的起点是启动完整原生 CTest 旅程，终点是进程退出。每次成功都验证原生输入、取消另存后重试、归档和导出。前四对的八个产物均为 220×228，同一个文件 SHA256 `624e0559e11a08c26d6defdcd4d54fc169a96006f4e0c0c90ce5e497712b6b8b`。第五对两个版本都在窗口首次取像的前置检查失败：Win32 三个采样点均属于覆盖测试页的其他窗口，两版最后一次均有 39,600 个像素不符，尚未进入拼接。另一次早期基线运行在取消另存后的第二次 Ctrl+S 等待超时。保留失败记录，不用本批结果认定整段加速。

| 轮次 | 基线 s | 候选 s |
| ---: | ---: | ---: |
| 1 | 13.16 | 2.23 |
| 2 | 5.00 | 2.17 |
| 3 | 2.18 | 2.17 |
| 4 | 2.19 | 2.19 |
| 5 | 5.24，初始桌面图未匹配 | 5.31，初始桌面图未匹配 |

原始运行保存在本 Change 的 `temp/dev/2026-12-01-project-efficiency/native-scroll-serial.json` 及 `native-startup.json`。上面的两份 CMake 构建目录各保留了 `scroll-capture/RelWithDebInfo/scroll-initial-presentation.json`，含系统给出的窗口归属与实际像素覆盖范围。复验时提供独占测试桌面，并从同一完成条件计时。

```powershell
python .agents/dev/archive/changes/implemented/refactor_2026-12-01-project-efficiency/bench/native_scroll.py "$task/app-base-build" artifacts/cmake/application-windows "$task/native-scroll-recheck.json"
```

## 集成复验

- Windows 完整应用定向检查先通过 15 项中的 14 项，包含两处选区的首次绘制、原生录制两种格式、媒体归档、TLS 三类媒体和退出。长图的首次 Ctrl+S 能打开真实选择器，取消后合成第二次 Ctrl+S 偶发超时，旧基线也曾出现。复验等待原选择器释放、重新激活真实窗口并点击工具条的另存按钮。新选择器确认绝对路径，实际保存与归档返回完全一致的像素，连续三次通过。独立的首次 Ctrl+S 保留为快捷键检查。原始日志为 `windows-final-tests.log` 和 `scroll-last-tests.log`。[长图旅程](../../../../../../../../tests/qt/scroll_capture_tests.cpp)
- Windows Qt Debug 和 Release 各 4/4，覆盖编辑器、录制工具栏、媒体工作区和归档。重新生成的 15 份 Release PNG 与基线逐名、逐字节摘要相同。核心 45/45，Rust 20/20，带锁定 NSIS 的包元数据 11/14，其余三项需要 Linux。
- Windows 60 秒 MP4/GIF 的实际裁剪、完整时间轴和进程采样已有对照。5 对真实 TLS 回环覆盖相同文件字节及双端持久回执。Windows 开发 ZIP 已从真实程序窗口验收中文路径、原生拖选、重复覆盖、退出和程序文件清理。[录制](07-recording-frames.md) · [回环](09-transfer-completion.md) · [打包](03-distribution.md)
- 正式 Linux 文件、原生混合 DPI、真实 Wayland 桌面、录音设备切换和同网双机尚缺对应场景。仓库 `main` 的推送触发双系统应用、安装和 Qt 回归工作流，物理桌面和设备样本独立记录。
