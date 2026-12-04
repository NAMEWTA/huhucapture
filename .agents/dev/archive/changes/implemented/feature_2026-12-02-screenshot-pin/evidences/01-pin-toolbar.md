# 截图工具栏贴图验证

[任务](../tasks/01-pin-toolbar.md)

本地执行通过。验证对象为 `main` 基线 `7a36cb1bcb39f3abbb256ff58da9a9c7bf926ef2` 加本任务工作树修改，产品版本为 `0.0.2`。运行环境为 Ubuntu 26.04.1 amd64、Qt 6.12.1 和 Rust 1.97.1。完整 Linux 应用以 `RelWithDebInfo` 构建。

- `cmake --preset core`、`cmake --build --preset core --parallel 2` 和 `ctest --preset core` 成功，45 项通过。
- `cmake --preset qt-validation` 启用桌面组件验证。构建并运行 `qt_capture_session`、`qt_editor_components`、`qt_media_workspace` 和 `qt_language_catalog`，4 项通过。截图组件用例检查可见图钉按钮、提示、无障碍名称、忙碌时禁用、取消输出后恢复，以及实际提交的像素。
- `cmake --preset qt-application-linux` 配置成功，构建 `huhucapture` 和受影响的验证目标。设置 `XDG_SESSION_TYPE=x11`、移除继承的 `WAYLAND_DISPLAY` 并通过 `dbus-run-session` 运行 `ctest --preset qt-application-linux -R '^(capture_workspace_(tests|placement|unavailable)|qt_(capture_session|capture_placement|editor_components|media_workspace|language_catalog))$'`，8 项通过。工作区用例覆盖真实抓屏、选区像素、系统剪贴板、归档、普通编辑、贴图工具栏关闭、连续截图和取消另存为。
- 同一 X11 环境运行 `ctest --preset qt-application-linux -R '^qt_settings_controller_x11$'`，1 项通过。用例通过真实 X11 输入验证抓屏快捷键组合的注册与激活。
- 用完整应用、Xvfb 1024×768 和 Openbox 3.6.1 执行 `pin-desktop.py`。普通启动后以鼠标框选 220×160，点击工具栏图钉。另一应用获得焦点后，贴图仍盖住重叠区域。X11 窗口状态包含 `_NET_WM_STATE_ABOVE`。拖动使窗口从 `(490,370)` 移到 `(620,315)`，图片取样一致。按 Esc 关闭。再次从普通启动入口向同一进程转发截图，按 Enter 完成复制，生成一份 220×160 的归档 PNG，像素取样与屏幕夹具一致。打开和关闭贴图期间归档为空。

本机原件位于 `temp/dev/2026-12-02-screenshot-pin/tasks/01-pin-toolbar/run-01/`。核对 `core.log`、`qt-validation-retry.log`、`production-retry.log`、`production-x11-ctest.log`、`x11-shortcut-regression.log` 及 `production-x11-05/journey.log`。同一 GUI 目录保留图钉、置顶、拖动和再次截图的 PNG。

首次生产 CTest 沿用宿主 Wayland 环境，两个 X11 旅程等待采集超时。改用独立 X11 环境后同一构建全数通过。桌面脚本未通过合成 F1 事件发起截图，完成路径采用普通启动与单实例转发。Windows、Wayland 合成器、实体混合 DPI 和安装包未在本轮实测。
