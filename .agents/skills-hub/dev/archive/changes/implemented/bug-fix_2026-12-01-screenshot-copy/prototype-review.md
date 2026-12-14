# 截图复制原型走查

[可交互 HTML](prototype/index.html) 可直接用浏览器打开。没有外部资源。版本为原型资源 SHA-256 `d371828c0c4c1cbb9415d2953791d04488ad5d8eec0f82cc611c0e0010b95063`。本轮快照位于项目根的 `temp/dev/2026-12-01-release-reset/prototype-d371828c.zip`。

参考了 `CaptureWindow::Surface::refresh`、`EditorWindow::requestOutput`、`EditorWindow::closeEvent`、`ScrollController` 和 [桌面界面设计](../../../../../../../docs/design.md)。原型采用截图暗色画布、44 逻辑像素操作高度，以及编辑器的单一备注输入。归档、系统剪贴板、图像合成和时延使用模拟数据。实际 Qt、输入法、文件权限、像素和性能验收由 [规格](spec.md) 定义。

| 走查场景 | HTML 和行为定位 | 已观察的原型结果 |
| --- | --- | --- |
| 框选与快速复制 | `#surface`、`#selection`、`#toolbar`、`requestCopy`、`finishCopy` | 拖动更新选区。复制按钮、Enter 和双击提交。快任务不显示准备提示，只增加一项归档，模拟接收窗口可以粘贴新图。 |
| 慢提交和取消 | `#image-status`、`requestCopy`、`cancelOutput`、`later` | 等待时是普通光标，提交控件禁用。达到延迟后显示局部提示。归档提交后按 Escape，归档仍存在，剪贴板保持前一次内容。 |
| 失败、编辑和重新输出 | `#note`、`#history-list`、`#clipboard-result`、`finishCopy` | 写入失败后可再次复制。编辑预算失败保留长备注。模拟剪贴板占用显示已归档路径，历史复制和重试均保留备注末行。编辑器取消后焦点回到备注。 |
| 长图已成图后复制 | `#mode` 的 `scroll`、`changePath`、`requestCopy` | 按 Ctrl+C 后可以在模拟接收窗口粘贴完整长图。 |
| 重置和窄窗 | `#reset`、`reset`、`@media (max-width: 660px)` | 键盘确认重置后回到框选，历史和模拟接收状态清空。430 像素宽时备注面板排在图像下方，文档无横向溢出。 |

2026-12-01 使用 Ego Lite Chromium，从本地文件在 1463 × 894 和 430 × 860 视口实际操作。浏览器截图接口重试后仍超时，本次记录实际浏览器控件、键盘、DOM 布局与结果，无截图。Ego Lite 提示可更新，本次走查使用已安装版本。

## 用户确认

当前未收到此版本的体验确认。打开原型后，可先用“等待后完成”体验反馈，再从“图像标记”输入备注，切换“归档后剪贴板被占用”并从归档恢复。此记录作为 #12 的体验对照，正式包仍按实际 Qt 与归档验证结果准入。
