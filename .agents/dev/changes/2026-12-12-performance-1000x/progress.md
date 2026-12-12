# 实施进度

[计划与依赖](plan.md) · [规格](spec.md) · [研究基线](measurements.md) · [审查](review.md)

2026-12-12，用户在研究委托后授权直接实施。当前分支 `main` 的原版基准固定为 `2f0b7d2b8a185b9d7abab6f5487a3c2a43c89ddb`。以下按实际结果更新，条件试验只有进入名单才实施。

| 票据 | 状态与依据 |
| --- | --- |
| 01 | [X11 两次与六次追加已各跑 10 对 A/A](evidences/01-baseline.md)。旧剪贴板和错误记录被拒绝 |
| 02、03、04、06 | [编辑](evidences/02-editor-cost.md)、[复制](evidences/03-copy-cost.md)、[桌面生命周期](evidences/04-desktop.md)及[历史](evidences/06-history-cost.md)已在 X11 跑通，协议 3 已补齐剪贴板尺寸、文字、稳定路径和历史动态封面的核对 |
| 05 | [实时录制、两种停止出口和完整解码](evidences/05-recording-cost.md)已在 X11 跑通。原计时驱动曾跳过输入时点，已按固定时间表逐次投递 |
| 07 | [完整筛查和选择](evidences/07-ceiling.md)。同版两轮 126.976 / 119.880 秒。自动滚动名义下界 5.176 秒 |
| 08–12 | [08 保留到整合复测](evidences/08-hover.md)，5 对总编辑中位等待缩短 23.4%。[09 局部更新](evidences/09-region.md)首版另跑 5 对，编辑等待缩短 53.9%。追加缩放测试发现错列，原候选撤回。已加入二次缩小及非整数缩放的回归检查，组合版已在九档缩放上完成 17793 次原版对照和 840 次 4K 完整重绘对照，另做独立配对。[11 存储量与上限回归，已撤回](evidences/11-png.md)。10、12 未入选 |
| 13 | [组合验证](evidences/13-integrated.md)已过 core 44 项、Qt Debug 与 Release 各 99 项、生产预设 124 项和 Rust 7 项。原版授权首帧崩溃已修复，[7 个真实流场景](tasks/13-integrated.md#集成前发现的稳定性阻碍)、Wayland 窗口挂接、独立复制、手动长图、重复关闭与同目录回退均通过。音频有间歇性失败，最近完整一轮 6/6。独立成套计时已预注册 |

实机 Windows、用户桌面上的 Wayland 授权、音频硬件和用户物理操作尚未验证。Linux 虚拟桌面与组件数据按层记录。
