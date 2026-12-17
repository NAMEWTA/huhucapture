# 04 桌面入口与退出

[任务](../tasks/04-desktop.md) · [真实宿主](../../../../../../../../tests/qt/performance/desktop.cpp) · [运行方法](../../../../../../../../docs/performance.md)

`temp/dev/2026-12-12-performance-1000x/measures/07-screen.jsonl` 在原版 `2f0b7d2b` 上用 `startup`、`desktop` 两个独立场景。首次筛查 A 列用例从 Python 调用创建进程计时，进入 C++ 前约 14.3 ms，一次性宿主到可见底图 185.5 ms，首次拖选 17.9 ms。采用与一次性入口对应的 `StartupRequest.oneShot` 启动组合根，实际参数解析和原生可执行文件由现有 CTest 另测。

驻留场景先确认快捷键可用，用 XTest 发送 F1，核对屏幕截图和合成页面，选取后钉图，检查原图、位移 18×12 和关闭。再次唤起，识别固定 UTF-8 二维码，点击复制，子进程按本次标记读到完整文本。两次触发到显示及选区分别合计 437.1 和 64.4 ms。钉图 52.0 ms，移动关闭 1.9 ms，QR 与外部读取 60.3 ms。请求退出并按系统流程显式结束剪贴板持有，要求唯一成功退出信号。到宿主销毁 9.2 ms，再到进程结束及读完输出 9.7 ms。

隔离目录在每个进程新建。X11 窗口系统同步、会话输入和合成热键可复测，不能替代真实混合 DPI、负坐标多屏、物理热键、授权回执、系统托盘或实机更新。单实例交接、剪贴板仍被使用时退出及设置自启动另看 [M4](../measurements.md) 和组合阶段的生产测试。

## 集成版

`13-final-app-tests.log` 中 `startup`、`qt_single_instance`、`qt_application_one_shot`、`qt_application_primary`、`qt_qr_service`、`qt_desktop_shutdown`、`qt_application_clipboard_owner`、`qt_settings_autostart` 均通过。初测 M4 的自启动问题在最终生产套件未重现。进程复用与重建的 fd、线程、内存和清理结果见 [13 的连续使用记录](13-integrated.md#组合版连续使用)。
