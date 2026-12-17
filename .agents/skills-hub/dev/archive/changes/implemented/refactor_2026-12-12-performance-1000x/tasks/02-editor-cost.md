# 02 找出编辑时可省掉的工作

[编辑实测](../evidences/02-editor-cost.md)　[规格](../spec.md) J3、J4、C1–C3　[计划](../plan.md) · [测量方法](../measurements.md)

**直接依赖**　[01](01-baseline.md) 的场景格式、外部接收器和校准方法。

**交付**　可重复的批注及密集编辑轨迹、每阶段等待与无变化比例。区分命中、绘制、效果重建、备注排版、导出和最终复制。

## 范围

只维护拟新增的 J3、J4 场景和独立诊断。按 [M5](../measurements.md) 从 [EditorCanvas](../../../../../../../../src/ui/qt/EditorCanvas.cpp) 的 `mouseMoveEvent`、`resolveHover`、`paintEvent` 追到 `renderSnapshot` 和 [批注合图](../../../../../../../../src/services/rendering/QtAnnotationRenderer.cpp)。基准首次打开和加载成本单列，不能把候选的额外准备藏到预置步骤。

## 验收

- [ ] 固定 1/10/50 批注及 1000 图形两种布局的生成种子、文本、图层、缩放、指针轨迹和期望图。按规格逐步回放，实测输入到画面及独立交付。另用 10 图形、小视口和混合 DPI 区分固定开销。无变化移动按同一探针分组。
- [ ] 分开记录命中候选数、`update` 请求、真实绘制事件、图形调用、受影响区域、GUI 心跳、快照和导出耗时。补一条同长度的全覆盖轨迹，区分绘制被合并与图形实际少处理。诊断外至少 5 对重复对照，计算可删除等待的上界，说明能否支持 [B](../design.md)。
- [ ] 嵌套点击、普通序号滚轮、缩放、中文 IME、行内编辑、输入框撤销、分叉重做、失焦取消、擦除和马赛克均按步骤核对。最终像素、完整文字、实际尺寸、上次有效输出和历史标识有可核验记录。任何误差先定位，禁止用丢事件解释提速。
- [x] 对照 `history`、`editor_document`、`annotation_regions`、`mosaic_pixels`、`qt_editor_components`、`qt_annotation_render`、`qt_editor_preferences`。把投递缺证与真实行为差异分列。
