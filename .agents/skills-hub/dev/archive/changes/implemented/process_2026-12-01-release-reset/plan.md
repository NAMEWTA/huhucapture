# v0.0.1 发布重置实施计划

交付四种本机正式安装包、来源完整的聚合，以及 GitHub 上唯一的稳定 Release 与标签。[规格](spec.md)

| 票据 | 直接依赖 | 结果 |
| --- | --- | --- |
| [00 合并所有分支](tasks/00-merge-branches.md) | 远端分支审查和实际祖先关系核对 | 最终源提交 `7b0d1ca` |
| [01 发布入口](tasks/01-release-contract.md) | 全新安装决定 | 同源发布工作流和 v0.0.1 版本定义 |
| [02 正式候选](tasks/02-formal-candidate.md) | 00 的最终源提交、01、当前文档、拟发布的功能代码 | 正式聚合及同 SHA 原生证据 |
| [03 GitHub 切换](tasks/03-cutover.md) | 02 的成功候选、旧对象与字节核对 | 可下载的 latest、清理后的 Release 和标签 |

四项发布任务均已完成。发行验收记录最终 GitHub 对象、公开下载和旧标签清理。[发行验收](evidence.md) · [整批结果](../process_2026-12-01-qt-relaunch/program.md)
