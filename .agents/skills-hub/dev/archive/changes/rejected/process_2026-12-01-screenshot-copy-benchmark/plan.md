# 截图复制同机性能对照

2026-12-02，用户说明目前只有 Windows 机器，决定取消本次专项测量。直接截图复制、编辑后复制和长图复制均未开展本次同机采样，未取得延迟、GUI 心跳或峰值工作集的对照数据。Issue #12 的功能修复已验收并关闭。[功能验收](../../implemented/bug-fix_2026-12-01-screenshot-copy/evidence.md)

## 原定采样方案

在同一参考桌面准备可运行的基线 `34af8a1495fa70a291bf4cd74f668a03e6f692d1` 和候选，使用相同优化配置、输入、归档位置和接收进程。沿原票据测量直接复制、编辑后复制和长图完成后的复制，记录独立进程读到新图的时间、GUI 心跳、峰值工作集和各阶段耗时。交付样本数、原始数据、重复性与实测结果适用的环境。[原采样票据](../../implemented/bug-fix_2026-12-01-screenshot-copy/tasks/02-measure-copy.md) · [验证指南](../../../../../../../docs/validation.md#性能测量)

原目录为 `.agents/skills-hub/dev/changes/2026-12-01-screenshot-copy-benchmark/`，归档位置为 `.agents/skills-hub/dev/archive/changes/rejected/process_2026-12-01-screenshot-copy-benchmark/`。
