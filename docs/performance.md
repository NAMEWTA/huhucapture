# 桌面性能对照

[验证矩阵](validation.md#性能测量) · [构建](building.md) · [测试入口](../tests/qt/performance/probe.cpp) · [配对驱动](../tests/qt/performance/compare.py)

`desktop_performance` 链接当前的生产应用库，只在显式请求时编译。它会发送 F1 和滚轮事件、移动指针、录制桌面并替换系统剪贴板。**仅在没有用户会话、真实内容或共享剪贴板的专用测试桌面执行。** 所有归档、配置和导出使用临时目录。常规 CTest 中的 `performance_report` 只检查记录和汇总规则。

## 编辑器局部刷新

悬停只在手柄显示状态改变时申请重绘。对可安全局部刷新的图形，画布按损伤区域筛选仍需按原顺序绘制的对象。重叠轮廓会让 Qt 对大量图形重复裁剪多个窄条，绘制像素减少也可能增加用户等待。[画布](../src/ui/qt/EditorCanvas.cpp) 对至少 64 个活动图形的文档检查多片损伤区域。若超过半数图形可能相交，就扩大到整幅刷新。这个判断只扩大重绘范围，不改变命中、图层顺序或导出。

对照时同时运行 `editor-small`、`editor-sparse` 和 `editor-overlap`，分开检查指针移动、拖动、撤销、重做和输出。检查同一文档中孤立图形仍可局部刷新，并验证密集图形撤销重做后的画面。

## 复现一次对照

在同一主机上按构建指南准备两份同配置的生产构建，均启用测试并包含同一版驱动。只改变待测的产品代码。Linux 示例假设已配置 `qt-application-linux`，Qt、原生依赖和视频样本与 CI 一致。先设 `A_DIR` 和 `B_DIR` 为各自的构建目录，`FIXTURES` 为含 `valid.mp4` 的视频样本目录。配对期间不要同时构建或运行其他基准。

```bash
set -eu
cmake --build "$A_DIR" --target desktop_performance --parallel 2
cmake --build "$B_DIR" --target desktop_performance --parallel 2
export HUHUCAPTURE_PERF_MP4="$FIXTURES/valid.mp4"
run="$(mktemp -d)"
export HOME="$run/home" XDG_CONFIG_HOME="$run/config" XDG_DATA_HOME="$run/data"
export XDG_STATE_HOME="$run/state" XDG_CACHE_HOME="$run/cache" XDG_RUNTIME_DIR="$run/runtime"
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_STATE_HOME" "$XDG_CACHE_HOME"
mkdir -m 700 "$XDG_RUNTIME_DIR"
unset WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS SESSION_MANAGER DISPLAY XAUTHORITY
driver=tests/qt/performance/compare.py
xvfb-run -a -s "-screen 0 3840x2160x24 -nolisten tcp" env QT_QPA_PLATFORM=xcb \
  python3 -B "$driver" "$run/calibration.jsonl" --isolated --a "$A_DIR/desktop_performance" \
  --cases loopback scroll-save scroll-copy --pairs 10
xvfb-run -a -s "-screen 0 3840x2160x24 -nolisten tcp" env QT_QPA_PLATFORM=xcb \
  python3 -B "$driver" "$run/editor.jsonl" --isolated \
  --a "$A_DIR/desktop_performance" --b "$B_DIR/desktop_performance" \
  --cases editor-small editor-sparse editor-overlap --pairs 5 --seed 20261212
python3 -B "$driver" "$run/editor.jsonl"
```

去掉 `--b` 会交错比较相同的二进制。文件名必须全新，首行含构建和 Python 驱动的 SHA-256、主机、用例顺序、种子、配对数及层名。每条记录包含角色、轮次、实际顺序、进程墙钟和场景结果。保存两版的源码、工具链、依赖、字体、输入摘要、桌面状态与命令，才能解释同名场景间的差异。层名只是标签，驱动不会清系统页缓存或自动执行预热。

## 样本及边界

| 用例 | 操作和核对 |
| --- | --- |
| `loopback` | 空事件循环与图形系统同步 100 次，独立进程连续两次读取相同文本。每次接收先核对新的剪贴板标记 |
| `startup`、`desktop` | 启动一次性应用实例，核对首次拖选边界和固定图案像素。驻留实例走原生 F1，钉图、移动、关闭，再截取固定 QR、复制文本并退出。Linux 另计进入 main 前和退出回执后的进程时间 |
| `copy-1080`、`copy-4k` | 文字界面与固定种子的高细节像素。核对真实截取、唯一归档和独立进程收到的 PNG 的宽高、像素和编码字节 |
| `notes-1`、`notes-10`、`notes-50` | 批注、中文输入、末项移动、再选中、撤销重做、复制和按实际画布尺寸复核 |
| `editor-small`、`editor-sparse`、`editor-overlap` | 4K 源图上 10 或 1000 个图形。每 4 个空白移动跟 1 个可见目标，24 组共 120 次输入。逐次同步并核对光标，随后 20 次拖动、撤销重做各 10 或 100 次，再归档和另存 |
| `scroll-save`、`scroll-copy` | 原生自动滚轮每次净移 24 行，2 次后另存，或在固定页头下追加 6 次再复制。逐像素核对成品 |
| `record-gif`、`record-mp4`、`record-region` | 同一 4K 内容，整屏 GIF、静音 MP4 和 640×360 静音 MP4。静止、指针、局部滚动与变化各 15 秒。控件可见时停止复制，隐藏时外部完成、另存并从历史复制。核对稳定路径、另存字节、完整解码、尺寸和帧数。加 `-short` 只做 3 秒诊断 |
| `history` | 1000 项，PNG/GIF/MP4 各 800/100/100，首屏、翻页返回、接收图像与视频路径。核对每项顺序、PNG 与透明 GIF 中央 8×8 区域的已知颜色。视频在计时结束后单独解码源样本，与已显示封面中央 8×8 区域逐像素比较。`history-empty`、`history-small`、`history-10k` 另测 0、10、10000 项。MP4 输入摘要固定在 [生成器](../tests/qt/performance/history.cpp) 内 |

用一组 `--cases` 依次指定 `startup copy-1080 copy-4k notes-1 notes-10 notes-50 editor-sparse editor-overlap scroll-save scroll-copy record-gif record-mp4 record-region history desktop` 可重放上述主流程。每个场景启动新进程、生成合成输入。录制从按下启动到工具栏进入录制态，扣除固定内容时长，再计入超时、停止、排空和交付。录制态不能证明首个编码帧已落盘。初始画面先显示，之后每 50 ms 触发一次计时器。60 秒内 `source_ticks` 计入 1199 次 `advance()` 和最后一次停止时点。静止阶段不强制重画，时点数量不同于实际采集帧数。延迟至少一整步的次数和最大延迟单列。完整解码且至少三帧仅用于筛查，成片节奏、音频和设备回退须单独复核。Windows 需要隔离的本机交互桌面，不能用 Xvfb 代替。此驱动未覆盖 Wayland 授权、真实音源、物理屏幕刷新及混合 DPI。

## 怎样读结果

- `wait_ns` 是场景内互不重叠的 `intervals` 总长。交互经 Qt 真实控件或会话接口投递，图形同步以 Qt 事件处理和显示系统往返为界。鼠标、文件选择及授权的人为停顿没有模拟成产品工作。一次性启动通过应用组合根发起，计入 Qt 初始化及首次拖选。测试图案在同一进程启动应用实例前显示，绘制准备时间单列在 `fixture_ns`，可能预热图形系统。参数解析、安装和打包另验。
- 复制以应用完成及另一进程读完两者中的较晚时刻为终点。图片解码和哈希复核可在终点后完成，复核错误立即判失败。`process_ns` 含生成、验证与清理。Linux 的进程和子进程 CPU、各自 RSS 峰值及 16 ms GUI 心跳最大间隔也含这些额外工作。各峰值不相加，不等同于系统总峰值。另一进程、显示服务器与 GPU 的消耗要分别解释。
- 每轮先求全部场景的等待和，再计算两版中位数之比。p95 为升序第 `ceil(0.95 n)` 个值。至少 5 对时程序还会以配对为单位有放回重采样 10000 次。区间只在配对独立时有意义。共享机波动、连跑相关性和样本不足都要单列，短试验不构成跨平台结论。
- 驱动遇到失败会保留记录并退出。返回内容损坏时保留测试进程的标准输出、错误输出和退出码。超时保留已收到的部分输出。协议 3 复核图片尺寸与摘要、二维码文本、文件路径及封面数。固定尺寸用例按预期宽高检验，批注扩展画布要求同一对返回相同尺寸。汇总时会拒绝缺失、重复、错序、耗时矛盾、桌面不同和配对结果不符。早期记录仅作筛查，缺失的内容不能追认。排查后换新文件重跑完整配对，保留失败原因。诊断追踪与正式运行分开。勿以工作量下降代替整轮实际改善。
