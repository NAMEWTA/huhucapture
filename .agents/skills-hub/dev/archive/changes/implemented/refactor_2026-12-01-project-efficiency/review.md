# 集成审查

基线 `b66f3a450b15c22ae030a0a207b420609406d2a7`。审查范围含截图动作到窗口映射、原生设备到编码、编辑快照到归档、接收流到持久回执，以及打包载荷的验证过程。[行为范围](spec.md) · [票据证据](plan.md)

## 规格

- Windows 在同一真实入口观察两个选区。空间允许时画布起点重合，超出工作区时采用最小的平移；长截图、录屏和二维码面板从选区外侧首次呈现。[定位结果](evidences/06-selection-placement.md)
- 长图、马赛克、编辑输出、DXGI 小裁剪、历史缓存和文件接收各自有相同工作量的可核对结果。启动速度、整机内存与四种包的 50% 或 100× 目标仍开放。[执行与结果](plan.md)
- 物理副屏、混合 DPI、Linux 实际 Wayland 桌面、设备切换和双机局域网为环境验收边界。[综合证据](evidences/05-journeys.md)

## 工程约束

- 采集服务负责原生屏幕匹配。Qt UI 负责工作区定位。录制与长图分别控制实际排除、读回和停止，复用同一份候选区域计算。[定位](../../../../../../../src/ui/qt/CapturePlacement.cpp)
- DXGI 保留与采集区等宽的 staging，GPU 资源成功映射后在同一采集线程解除映射。历史缩略图复用在原件租约核验通过后进行。归档的成功、接收的 EOF 和双端回执使用各自的结果。[录制](evidences/07-recording-frames.md) · [历史](evidences/08-media-ownership.md) · [传输](evidences/09-transfer-completion.md)
- 根工作树为 `main`。此外三个 worktree 的头分别为 `0ba8fe5`、`ddb1322`、`5680df4`，均已是 `main` 的祖先。本地和远端跟踪分支逐个核对祖先关系。保留可回查的检出和提交历史。
