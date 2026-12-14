# 编辑器绘画历史

绘画中的历史是当前编辑会话的图形序列。保存、复制或录制产生的磁盘媒体走独立的归档服务。[编辑文档](../../../../../src/editor/EditorDocument.h) · [媒体历史](../../../../../docs/media-history.md)

## 身份与状态

- `HistoryStack` 持有全部图形，绘制、命中和导出读取活动前缀。撤销与重做移动前缀边界，重做恢复同一对象和其原位编辑的内容。直接删除移除指定对象，撤销后新建则释放 redo 后缀。修改位置、样式、文本不另建历史项。[历史容器](../../../../../src/core/HistoryStack.h) · [批注操作规则](../../../../../docs/annotations.md#身份数据与历史)
- 延迟动作进入时解析弱所有者和单调票据 ID。隐藏的 redo 项仍可解析。只处理可见图形的动作还要在当前文档核对它仍处于活动前缀。永久删除、分叉丢弃、所有者销毁使相应票据失效，地址复用不能恢复旧身份。解除 hover、拖动和编辑等借用的回调须保持不可重入。[历史票据](../../../../../src/core/HistoryStack.h) · [编辑器调用](../../../../../src/ui/qt/EditorCanvas.cpp)
- 序号工具从活动图形计算下一号。批注编号单独按文档单调分配，取消、删除和分叉可以留下间隔，重做保留原编号、颜色与完整备注。内部历史票据 ID 用尽时先拒绝 append，以免动到还可重做的项。[编辑文档](../../../../../src/editor/EditorDocument.h) · [计数器与故障对照](../../../../skills/dev-formal-verify-image-storage/SKILL.md)
- 异步导出先在 UI 线程快照可见图形、完整备注和原图数据，再使用快照渲染。改变保存、拼接或擦除时，核对渲染范围、引用释放和取消重试后的归档数量。[快照与渲染](../../../../../src/ui/qt/EditorCanvas.cpp) · [保存与复制](../../../../../docs/annotations.md#合并导出)

## 维护验证

改变历史迁移或延迟操作时，用 `ctest --preset core --output-on-failure -R "^(history|editor_document|annotations|annotation_model|number_model|text_model)$"` 验证核心状态与身份。运行 Qt 的 `qt_editor_components` 核对实际按钮、文字焦点及导出。改动发号或前缀编辑时，补跑项目形式验证入口并看实际故障对照。跨线程或新对象所有权需要重新验证模型假设。[核心与窗口验证](../../../../../docs/validation.md#自动化入口) · [形式验证入口](../../../../skills/dev-formal-verify-image-storage/SKILL.md)
