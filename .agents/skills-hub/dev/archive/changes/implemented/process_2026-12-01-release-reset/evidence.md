# v0.0.1 正式发行验收

合并后的 `main` `7b0d1ca8dacab5f1aee251452652959eb6f3f5fd` 已正式发布为唯一公开的 `v0.0.1`。GitHub 已设为 latest。发布流程与本地回读均确认该提交和标签一致。[发布页](https://github.com/NAMEWTA/huhucapture/releases/tag/v0.0.1)

- [分支合并](evidences/00-merge-branches.md) 证实全部 9 个其他远端分支的 tip 进入 `main`，保留双亲提交。本地 core 45 项通过。
- [正式候选](evidences/02-formal-candidate.md) 包含同源验证、四种实际包的安装与关于页下载，以及对应源码。
- [切换记录](evidences/03-cutover.md) 证实实际公开下载的 SHA256、旧对象删除及最终版本身份。

2026-12-01 从 `.agents/skills-hub/dev/changes/2026-12-01-release-reset/` 归入 `.agents/skills-hub/dev/archive/changes/implemented/process_2026-12-01-release-reset/`。本次重发的范围是新安装和重新发布。原始发行清单与校验文件随归档保留，后续常规发布查阅当前发布指南。[发行清单](source/release-manifest.json) · [SHA256SUMS](source/SHA256SUMS.txt) · [构建与发布](../../../../../../../docs/building.md#版本与发行)
