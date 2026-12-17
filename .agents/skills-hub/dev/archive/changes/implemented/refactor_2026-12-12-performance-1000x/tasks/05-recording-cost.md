# 05 拆开录制期间的成本和停止后的等待

[录制实测](../evidences/05-recording-cost.md)　[规格](../spec.md) J6、J7、C3–C5　[计划](../plan.md) · [测量方法](../measurements.md)

**直接依赖**　[01](01-baseline.md) 的设备、配对、时基和文件接收协议。

**交付**　录制启动、稳态、停止、归档、交付的真实时间线与成品核验表。判断静态帧处理和第二轮检查各占多少，能否在不改变原件身份的情况下省去。

## 范围

维护录制场景及独立媒体复核。按 [会话契约](../../../../../../../../docs/recording-session.md)、[RecordingSession](../../../../../../../../src/recording/RecordingSession.cpp)、[RecordingController](../../../../../../../../src/app/RecordingController.cpp) 到 [工作区](../../../../../../../../src/app/MediaWorkspace.cpp) 和 [文件校验](../../../../../../../../src/services/media/MediaArchiveService.cpp) 的同一请求调查。不得改帧率、采样规则、编码或授权范围。

## 验收

- [ ] 每轮保存 60 秒固定内容的来源标识、实际截取时间和设备模式。测 GIF、MP4 整屏及 MP4 小选区，分别统计真实输入、接纳、丢弃、排空、编码提交和最终解码的帧时序。区分 GIF 合帧、视频时基转换与采集漏帧。检查首末帧、音画偏差、格式、回退原因和峰值，不能用预生成文件替代实时录制。
- [ ] 可见工具窗走停止复制，隐藏工具窗走外部停止、另存完成、历史复制同一归档。计入各自全部取回步骤。从停止到独立进程读到已归档稳定路径，逐次记录 `commitStaged` 和 `validatedLease` 进入次数、全量读取成本及二者间允许的外部变化。若不能证明内容始终不可变，禁止省略任何一次原有校验。对照全屏快速变化和长时间静止，列出增量策略失效成本。
- [ ] 重放静音、系统声、麦克风、双源、撤权、暂停、格式变化、取消、末尾截断、校验间替换、另存取消和归档失败。须区分完成、可恢复失败与零帧取消，保留临时或已完成路径，禁止发布半成品。
- [x] 对照 `recording_results`、`recording_time`、`frame_queue`、`qt_recording_pipeline`、`qt_gif_encoder`、`qt_mp4_encoder`、`qt_video_inspection`、`qt_hevc_inspection` 与原生录制检查。缺少真实设备或解码对照只报告缺口。
