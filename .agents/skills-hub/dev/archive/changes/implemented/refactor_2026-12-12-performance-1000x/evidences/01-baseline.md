# 01 原生自动滚动与计时

[任务](../tasks/01-baseline.md) · [环境与 M1](../measurements.md) · [重现方法](../../../../../../../../docs/performance.md)

## 原始运行

生产库为 `2f0b7d2b`，RelWithDebInfo，Qt 6.12.1，X11 专用 Xvfb。原件统一在 `temp/dev/2026-12-12-performance-1000x/`，下文省略前缀。`measures/01-aa.jsonl` 首行记录驱动身份。早期长图驱动二进制 SHA-256 为 `f4439f2820e37491bdfbf7a242aa1f1436686b7875f1b25bdc85c24d32d66c06`。其后为兼容异步弹窗统一了文件名填写方式、增加心跳、修改接收端等待并接入其他场景。整轮的驱动身份见 `driver-baseline.sha256`，数值分开看。

在 [环境](../measurements.md#复现入口) 下设 `R` 为隔离目录。下列计时命令须用未存在的文件名。只需复算时省略 `--a` 及其后的参数和 Xvfb。

```bash
cmake --build "$R/app" --target desktop_performance scroll_capture_tests --parallel 2
ctest --test-dir "$R/app" -C RelWithDebInfo --no-tests=error --output-on-failure \
  -R '^(scroll_capture_model|scroll_stitch|qt_scroll_progress|performance_report|scroll_capture_tests)$'
xvfb-run -a -s "-screen 0 4096x2304x24 -nolisten tcp" env QT_QPA_PLATFORM=xcb \
  python3 -B tests/qt/performance/compare.py "$R/measures/01-aa.jsonl" \
  --isolated --a "$R/app/desktop_performance" --pairs 10 --seed 20261212
```

## 观测

- `01-scroll-ctest.log` 5/5 通过。每对交错运行同一二进制，20 次另存、20 次独立接收全部成功。每次轮数分别恒为 2 和 6。逐行图案、16 行固定页头、最终尺寸、颜色空间、唯一归档、另存字节或同次剪贴板 PNG 都核验通过。
- 另存组最小、中位、最大为 1180.549、1234.635、1337.194 ms。复制组为 4312.766、4380.254、4750.974 ms。先逐轮相加，左右两列中位 5606.898 和 5625.666 ms，配对相对差绝对值 p95 为 3.49%。两种输出像素 SHA-256 分别是 `7814284275964be3b2a8beb1a0fe12c39044e18eaac0c1786adb28c86f0a983e` 和 `b4506398282c168c7df4333478dfc6ed36d4bbc580b489456861fb95985d483f`。
- 例取第 0 对 B 的另存。单调纳秒从 `96107902998855` 启动到 `96109037695376` 停止，至 `96109089240710` 完成，合计 `1186241855` ns。两次实际滚轮在 `96108024096726` 和 `96108776371799`。首段不含导出，20 次最短分别为 1132.067 与 4186.026 ms。
- 另用 `strace -ff -ttt -T -yy -s 60 -e trace=futex,fsync,fdatasync,linkat,unlinkat,openat,execve` 跟踪 `--isolated scroll-copy`，`measures/trace-scroll/trace.3235437` 的 12 次定时等待合计 4090.539 ms。M1 另有 1088.191 ms 的 4 次等待。与 `88 + 250n + 500(n−1)` 相符，规格条件下本机名义成本合计 5176 ms。中断、系统时钟误差及不同采样机制不能套用这个值。
- 3840×2160 复核，`measures/loopback.log` 内 100 轮无文档事件处理和图形同步最小、中位、最大 0.048、0.074、0.218 ms。独立进程两次读相同文本耗时 2.976、4.244 ms。Python 和 Linux 稳态时钟均以单调纳秒记录，系统报告分辨率 1 ns。事件轮询有约 1 ms 调度粒度，不能用报告分辨率冒充实际精度。
- `measures/controls/stale.log` 记录在新 Xvfb 上用 `--isolated --receive png BADMARKER` 的拒绝结果，`ok=false` 且退出码 1。`python3 -B tests/qt/performance/compare_tests.py` 覆盖缺样、重复、乱序、非正区间、重复计时、结果不同、平台不同、进程时间矛盾和失败状态。旧数据不计入成功。超时或非零退出记下错误并停止，不使用成功子集。

本票给其他场景提供可复测的 X11 协议。物理屏幕呈现、Windows、Wayland 真实授权和全部异常并未由上述回放覆盖。控制器的另存取消重试沿用原生长图测试。当前不能据此宣称跨平台验收通过。

补充 [Wayland 手动长图](13-integrated.md#受控-wayland-手动长图)。实际 Portal-wlr、PipeWire 与独立 Sway 会话下，刷新第一帧和最终全图均精确相符。两种输出各三次通过。仅此环境覆盖，不将人工对话确认或物理热键记为已验。

在 [Wayland 中断复验](13-integrated.md#手动长图中断与重试) 另测静止、已追加后改变源格式、守护进程中断和另存取消后重试。两种故障都保留完整上一幅图、显示明确错误并成功重试。真实授权撤销与竞争组合仍有缺口。
