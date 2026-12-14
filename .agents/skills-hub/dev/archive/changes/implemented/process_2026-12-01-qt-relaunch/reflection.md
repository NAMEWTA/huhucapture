# v0.0.1 重新发布会话复盘

2026-12-01 核对本项目 Codex 会话 `01a23071-4724-73d1-939a-29e6e35d2615` 中的需求、用户决定和发布执行记录，并对照 Git 提交、原生测试、公开发行和清理回读。事件时间使用 UTC。[整体验收](evidence.md)

## 已采纳并落实

1. **在最后一次合并后启动正式候选。** 本次直到合并历史时才确定发行标签的最终提交，前一轮候选已经构建并通过。把确定最终 SHA 放到发布指南的第一步，为标签所指提交取得同源证据。[合并记录](../process_2026-12-01-release-reset/evidences/00-merge-branches.md) · [发布指南](../../../../../../../docs/building.md#版本与发行)
2. **候选成功、发布成功和实际公开下载分别回读。** 本机 `gh` 下载大型聚合遇到 EOF 后，监控停止，正式候选仍为成功。最终从同一个正式制品读取了原始清单，由 Actions 验证完整聚合，再实际下载四个公开包。恢复步骤已加入现役知识索引。[故障与恢复方法](../../../../notes/errors/qt-release-candidate-download.md) · [切换验收](../process_2026-12-01-release-reset/evidences/03-cutover.md)
3. **把可粘贴新图作为复制计时的终点。** 11:13 用户要求已实现的 Issue 直接关闭。#12 的独立进程读图和原生回归支持功能收尾，现有证据可证明 PNG 编码次数和执行路径。验证指南新增复制场景和测量口径，保留同机耗时与资源数据的后续工作。[原生证据](../bug-fix_2026-12-01-screenshot-copy/evidences/01-native-copy.md) · [性能测量](../../../../../../../docs/validation.md#性能测量)

## 未采纳

- **沿用合并前候选作为正式版。** 11:18 用户选择以合并后的提交为标签目标。发布器按完整 SHA 核对正式候选、其余验证和当前 `main`。[正式候选](../process_2026-12-01-release-reset/evidences/02-formal-candidate.md) · [发布准入](../../../../../../../scripts/publish-qt-release.py)
- **把本机必须完整下载 Actions ZIP 固化为发版前置。** 当前工作流已经负责整包下载、验证和发布前回读。将先前的本机做法固化会增加一条重复的大文件传输链。[正式发布工作流](../../../../../../../.github/workflows/qt-release.yml)

## 当时的待办

- **同机对照截图复制性能。** 原计划在同一桌面用独立接收进程采样，用户随后取消了该专项。原型的模拟时延随走查记录保留。[专项关闭记录](../../rejected/process_2026-12-01-screenshot-copy-benchmark/plan.md) · [原型走查](../bug-fix_2026-12-01-screenshot-copy/prototype-review.md)
