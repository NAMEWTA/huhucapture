# 文档地图

下载安装、功能和快捷键从 [项目 README](../README.md) 开始。版本变化和安装资产见 [更新记录](../CHANGELOG.md)。

## 应用与界面

| 想了解什么 | 文档 |
| --- | --- |
| 平台和桌面支持 | [平台支持](platform-support.md) · [Apple Silicon 构建与验证](macos.md) · [运行边界与数据保护](runtime-boundaries.md) |
| 代码职责与维护 | [架构](architecture.md) · [工程约定](conventions.md) · [贡献指南](../CONTRIBUTING.md) |
| 启动与退出 | [Qt 应用](qt-application.md) · [命令行与单实例](qt-startup.md) · [对象与退出生命周期](qt-lifetime-review.md) |
| 设置、样式和翻译 | [界面设计](design.md) · [桌面窗口](qt-desktop.md) · [设置控制器](settings-controller.md) · [语言](languages.md) · [品牌](brand.md) |
| 编辑图片和导出备注 | [批注](annotations.md) · [Qt 编辑器](qt-editor.md) · [编辑偏好](editor-preferences.md) · [二维码识别](qr-recognition.md) |

## 截图、录制与媒体

| 想了解什么 | 文档 |
| --- | --- |
| 截图来源、选区、工作区 | [原生截图](screen-capture.md) · [选区模型](capture-selection.md) · [截图和录制协调](capture-workspaces.md) · [窗口激活](window-activation.md) |
| 滚动长截图 | [拼接与长截图](scroll-capture.md) · [实际读屏验证](scroll-test-evidence.md) · [桌面完成入口](desktop-capture-action.md) |
| Linux 桌面授权和采集 | [Portal](linux-portal.md) · [请求寿命](portal-capture-lifecycle.md) · [PipeWire](linux-pipewire.md) · [已授权采集源](live-capture-source.md) · [Wayland 帧刷新](wayland-capture-refresh.md) |
| 录制状态、控制和帧 | [录制会话](recording-session.md) · [录制界面](recording-ui.md) · [控件捕获保护](recording-controls.md) · [帧规范化](frame-normalization.md) |
| 编码和视频检查 | [Linux 录制](linux-recording.md) · [软件编码依赖](software-codecs.md) · [视频完整检查](video-inspection.md) · [HEVC 样本](hevc-fixtures.md) |
| 输出、归档与系统剪贴板 | [媒体历史](media-history.md) · [媒体工作区](media-workspace.md) · [桌面服务](desktop-integration.md) · [剪贴板寿命](clipboard-lifecycle.md) · [文件定位验证](file-revealer-test-evidence.md) |
| GIF 编码与校验 | [Rust GIF 库](rust-bridge.md) |

## 构建、验证与发行

| 想了解什么 | 文档 |
| --- | --- |
| 还原依赖和验证实际入口 | [构建与发布](building.md) · [验证指南](validation.md) · [桌面性能对照](performance.md) · [受控 Wayland 桌面](validation-desktop.md) · [Portal-wlr 验证环境](portal-wlr-validation.md) |
| 包与安装 | [Qt 打包与正式发行](qt-packaging.md) · [安装生命周期](installation-validation.md) · [Windows 安装器](windows-installer.md) |
| 关于页下载 | [下载更新](updates.md) · [更新清单与验证](qt-updates.md) |
| 构建平台运行时 | [Windows Qt](windows-qt-source-build.md) · [Linux Qt 与 ICU](linux-qt-source-build.md) · [AppImage runtime](appimage-runtime-source-build.md) |
| 核对版权、对应源码与构建记录 | [发行通知](distribution-materials.md) · [原生来源](native-source-materials.md) · [Rust 工具链材料](rust-toolchain-materials.md) · [源码档案](source-bundles.md) · [第三方通知](../third_party/NOTICE.md) |
