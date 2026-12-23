# 01 验证记录

**对象**：main 基线 5dafae3 及本 Change；Linux、Qt 6.12.1、CMake/Ninja，Qt offscreen。使用真实 EditorWindow、EditorCanvas、MediaWorkspace 和文档模型；事件为 Qt 测试驱动，不是物理鼠标键盘。

| 验证 | 观察 |
|---|---|
| 基线失败 | 画两个矩形，第二个为显式选择，将指针移到第一个，按 Delete。基线未保留第一个矩形，命中回归断言 “Delete removes the selected rectangle, not its hovered neighbour”。基线源码另只在 macOS 映射画布 Backspace。|
| 修复后同一路径 | Delete 只移除第二个；键盘自动连发不误删第一个；点击第一个，指针离开画布，再按 Backspace 可删除；无目标再次按键无变化。|
| 文字输入 | 批注输入 abc，再按 Backspace 得到 ab，对象仍存在；Esc 返回画布，再按 Backspace 删除该批注。既有文本切换、编辑失焦、撤销、导出与绘制测试继续通过。|
| 组件回归 | 用 qt-validation 预设构建 qt_editor_components；100%、150% 各运行全套通过。300% 使用 3840×2160 虚拟屏运行相同程序通过。默认小虚拟屏硬设 300% 时另有内联批注的布局/焦点断言失败，不能据此声称所有小屏布局均通过。|
| 宿主入口 | 启用 HUHUCAPTURE_DESKTOP_VALIDATION、选择 offscreen，构建和执行 qt_media_workspace。普通 Edit 实例可见且具有 WindowStaysOnTopHint，显式关闭成功；已有真实宿主的编辑、另存为、剪贴板和窗口生命周期场景通过。|
| 共享核心 | ctest --preset core：44/44 通过。|

复现：先按仓库说明准备 Qt 6.12.1。以 core、qt-validation 两个预设分别配置、构建；在 Qt 预设用 ctest -R '^qt_editor_components$'，通过 QT_SCALE_FACTOR 调整倍率。300% 还需将 QT_QPA_PLATFORM 设为 offscreen:configfile=<JSON 文件路径>，直接运行测试程序。JSON 可以使用：

```json
{"synchronousWindowSystemEvents":true,"screens":[{"name":"virtual-4K","x":0,"y":0,"width":3840,"height":2160,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}
```

宿主回归在独立构建目录从 qt-validation 预设开启 HUHUCAPTURE_DESKTOP_VALIDATION，关闭 HUHUCAPTURE_X11_TESTS；构建目标 qt_media_workspace，用 ctest --test-dir <宿主构建目录> -R '^qt_media_workspace$' 运行。

**界限**：offscreen 不包含桌面窗口管理器。未执行依赖实际桌面的 capture_workspace 场景，仅更新其与普通 Edit 置顶契约不符的断言；本地桌面服务无法监听时未绕过限制。以上结果证明应用发送正确置顶请求和 Qt 编辑行为，不证明 Windows、macOS、X11 或 Wayland 的最终叠放效果。原生验收按任务文档操作。
