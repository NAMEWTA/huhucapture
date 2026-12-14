# 10 省去实测多余的成品画布写入或深拷贝

[未入选，见筛查](../evidences/07-ceiling.md)　[规格](../spec.md) J2–J5、C1–C3、C5　[计划](../plan.md) · [测量方法](../measurements.md)

**直接依赖**　[07](07-ceiling.md) 提供可省字节的分配栈、出现频率、来源条件和目标场景。

**交付**　复制和导出仍生成完整、独立的同一成品，以较少的整帧写入或搬移完成交付。

## 范围

按 [两种 C 设计](../design.md) 先选有证据且改动最小的一种。若是覆盖写入，仅涉及 [合图](../../../../../../src/services/rendering/QtAnnotationRenderer.cpp) 的无备注等尺寸快路径。若是已独占的成品，只在 [工作区](../../../../../../src/app/MediaWorkspace.cpp) 到 [归档](../../../../../../src/services/media/MediaArchiveService.cpp) 的受控交接处理。不得同时改压缩参数、校验次数或发布方式。

## 验收

- [ ] 分配、跨度、格式和元数据可证明，完整写入前不读取未初始化内容。交接必须有最终所有权、没有可写别名且借用已结束。不满足条件回原有独立分配或分离。按栈验证真实少了一步，对应 4K 字节量与诊断相符。
- [ ] 含源 alpha、非标准行距、DPR、预乘和非预乘、多列长注、无备注、撤销后导出、借用立即释放和源继续编辑。逐像素、逐字节核对实际大小、备注、色彩和同次 PNG。停止、内存不足或格式错误时保留原有有效结果及编辑状态。
- [ ] 对照 `qt_image_contract`、`qt_annotation_render`、`qt_editor_components`、`qt_media_archive`、`qt_media_workspace` 和各平台的真实粘贴。若独立接收端等待和主要资源都未过 [门槛](../spec.md)，或增加峰值及线程寿命，撤销候选。
