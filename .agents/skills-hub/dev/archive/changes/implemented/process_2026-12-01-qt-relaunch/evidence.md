# 重新发布整体验收

GitHub 三条 Issue 均为 `closed`、`completed`，开放数量为零。远端 `main` 包含九个其他分支及本地各命名分支的提交。合并后的正式候选验证通过并发布，GitHub 的唯一公开 Release 和标签是 [v0.0.1](https://github.com/NAMEWTA/huhucapture/releases/tag/v0.0.1)。

- 核对原生行为与 Issue 关闭，定量测量由后续 Change 跟踪。[截图复制](../bug-fix_2026-12-01-screenshot-copy/evidence.md)
- 核对项目入口、版本、许可和本地链接。[文档整理](../process_2026-12-01-docs-refresh/evidence.md)
- 汇总分支、候选、资产校验与旧发行清理证据。[发布重置](../process_2026-12-01-release-reset/evidence.md)

2026-12-01 从 `.agents/skills-hub/dev/changes/2026-12-01-qt-relaunch/` 归入 `.agents/skills-hub/dev/archive/changes/implemented/process_2026-12-01-qt-relaunch/`。三个成员 Change 均可沿原编排查阅，保留 3 条 Issue 的正文和 25 条评论。复盘已将可复用的方法落实到现役资料。[批次编排](program.md) · [会话复盘](reflection.md) · [长期知识](../../../../notes/index.md)

归档复核了 7 组同名票据与报告、历史记录与知识索引的路径和标题锚点、原型目录指纹，以及公开清单和四种实际发行包的 SHA256。本轮发布状态从 GitHub 回读，发行包使用上次按公开链接取得的本地文件重新计算哈希。

归档时复查此前三个发布监控 PID 均已退出。发布使用的临时合并工作树此前已移除。其余三个工作树在归档时仍登记，HEAD 均在 `main` 历史中，保留现有检出。
