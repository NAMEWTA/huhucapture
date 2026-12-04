# 01 验证原生复制、归档与回执

交付 [规格](../spec.md) 中的功能验收。使用已进入 `main` 的快照和 PNG 复用实现。当前可开工，需要实际 Windows 和 Linux 桌面运行器。

- 在 `qt-validation.yml` Debug 和 Release 中保留真实桌面输入并复验 X11、Wayland 与 Windows 所有权。Wayland 的 7 步包含新截图共享 PNG 和历史 PNG 两条独立路径。
- 在 `desktop_clipboard_tests` 验证跨进程实际像素和原归档 PNG 字节。用 `capture_window_tests`、`editor_component_tests` 和 `media_workspace_tests` 覆盖受理、重复提交、异步保存、取消、真实失败回执及归档留存。
- 用正式候选在实际桌面核对按钮、Enter、双击、编辑后复制和长截图复制。让独立接收程序粘贴新图，检查选区、备注和错误后重试。输入法编辑框内保留文本快捷键。

验收报告见 [01 原生复制](../evidences/01-native-copy.md)。
