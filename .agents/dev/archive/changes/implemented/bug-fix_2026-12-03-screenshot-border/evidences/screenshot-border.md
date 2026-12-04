# 截图边界验收

[任务](../tasks/screenshot-border.md)

## 根因与修复

参考图给出的现象与标记、贴图共用的画布相符。公开 v0.0.4 DEB 在隔离 X11 上重现了图像与桌面同色时消失的上边和左边。原实现对编辑器画布没有额外边框。选区另有两个缺口。纯蓝描边与相同颜色底图难以区分，居中的描边和控制点碰到显示面边缘会被裁切。上下空间不足的竖长选区还可能被工具栏横跨。

Qt 选区在实际轮廓内绘制深色和蓝色细线，贴近显示面边缘的控制点留在可见区域。真实选区越过显示面时由各面裁剪图形。竖长区域的工具栏优先在侧面换行，接近整屏时放入留出边距的内部。标记和置顶贴图在原有滚动画布之外加明暗双线，初次定位仍以实际画布原点为准。选区和编辑器继续由已有的裁剪、合成与媒体输出路径交付图像。

## 本地验证

开发基线为 `5d73a3638dc59e1bec0c9211a4717735f7a70b46`。X11 对照使用已下载并按 SHA-256 校验的公开 v0.0.4 Linux DEB，源提交 `0c134efbedb69de7ac52740ed37feb22e558e5e3`，和开发基线的差异为归档文档。修复后的应用为 Linux amd64 `RelWithDebInfo`、Qt 6.12.1，嵌入来源是最终发行提交 `cc91ab800f9775f4e2c2a71e090cb6ec9a1c014d`，`sourceDirty: false`。

- 两项 Qt 渲染回归在开发基线分别因选区内缺少反差、编辑器画布外没有完整双线而失败。竖长选区的布局回归在第一版修复中捕获了遮挡。三项回归均在最终修复通过。
- `cmake --preset core`、`cmake --build --preset core --parallel 2`、`ctest --preset core` 通过 45 项。
- `cmake --preset qt-application-linux` 和生产目标构建通过。用 `env -u WAYLAND_DISPLAY XDG_SESSION_TYPE=x11 NO_AT_BRIDGE=1 dbus-run-session -- ctest --preset qt-application-linux -R '^(qt_(capture|editor|media_workspace|annotation_render|settings_controller_x11)|capture_workspace_|scroll_capture_tests)'` 通过 13 项。含真实工作区剪贴板解码、归档、初始窗口放置、关闭、快捷键、长截图及批注。
- 独立 `qt-validation` 预设构建并运行 `qt_editor_components`、`qt_capture_session` 两项通过。最终源码已重新构建和复测。
- Xvfb 1024×768、Openbox、生产 EXE，通过正常启动和单实例转发重复框选。浅色、深色、与选框蓝色完全相同的源图，在 100% 和 150% 两种 Qt 缩放下均可辨认四条选区边。贴图的四边具有深色外线和白色内线，保持 X11 置顶。拖动前后每张截图内 36,936 个像素逐个与合成源对应，按 Esc 关闭后可继续截图。
- 两种缩放均确认贴近屏幕边缘的四个角点完整。复制归档和通过真实文件选择器保存的 228×162 PNG 都与截图逐像素匹配，18×15 的小选区复制也匹配。在 100% 的额外场景，240×767 的竖长选区两侧沿工具栏附近采样连续，普通标记窗口创建编号、键入备注，图像外框在批注面板打开后仍完整。
- 补充脚本最初遇到 X11 窗口查询竞争、启动后立即进入首个截图时的快捷键弹窗、150% 的窗口工作区限制和文件选择器英文标题差异。最终采用独立 X display、启动后走正常单实例激活、按实际窗口坐标检查画布，并完成相同路径复测。

本机原件在项目根 `temp/dev/2026-12-03-screenshot-border/`。复查 `final-build-identity.json`、`red-ctest.log`、`toolbar-red-ctest.log`、`final-core.log`、`final-ctest.log` 和 `final-qt-ctest.log`。对照目录为 `verified-baseline/`、`final-100/`、`final-150/`，同名日志记录动作及结果。重点截图是 `light-pin.png`、`blue-selected.png`、`desktop-edge-selection.png`、`tall-selection-toolbar.png` 和 `editor-annotation-pane.png`。重放入口为 `run-desktop.sh` 和 `desktop-border.py`，参数见 `commands.md`。

本次未在实体 Windows 桌面、实体混合 DPI 多屏或 Wayland 用户会话中人工走查边框。正式 Windows 原生应用、两平台安装和生产 About 下载以同源候选运行记录为准。图像分享沿现有媒体输出路径，未再发起一项实际局域网传输。
