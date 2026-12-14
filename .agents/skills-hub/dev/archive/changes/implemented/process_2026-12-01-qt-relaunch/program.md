# huhucapture v0.0.1 重新发布

本批覆盖 Issue 收尾、所有分支合并、当前产品文档与 GitHub 正式发布。快照保留 3 个正文和 25 条评论。重新核对后 GitHub 开放 Issue 为零。已实现的 #12 以完成原因关闭，#4 和 #5 的完成状态已复核。

## 完成状态

2026-12-01 交付时的 `main` 为 `7b0d1ca8dacab5f1aee251452652959eb6f3f5fd`，全部 9 个其他远端分支均为祖先。本地 core 45 项与同 SHA 的 Qt、原生聚合、视频验证和正式候选均通过。GitHub latest、唯一公开 Release 和唯一标签均为指向该合并提交的 `v0.0.1`。四种公开安装包已实际下载并验证哈希，7 个原 Release 和 7 个旧标签绑定已移除。[合并证据](../process_2026-12-01-release-reset/evidences/00-merge-branches.md) · [发布验收](../process_2026-12-01-release-reset/evidence.md)

## 成员与交付

| 状态 | 交付依据 |
| --- | --- |
| 已交付并关闭 #12 | 跨进程正确粘贴、失败保留、取消和重试有 Qt 原生回归证据。[截图复制](../bug-fix_2026-12-01-screenshot-copy/evidence.md) |
| 已交付文档 | 核对了语言入口、67 份 docs、实际包名、根 README 致谢与许可材料。[文档整理](../process_2026-12-01-docs-refresh/evidence.md) |
| 已发布 | Windows 与 Linux 的四种实际包、对应源码和同源验证通过，旧 Release 与标签已删除。[正式发布重置](../process_2026-12-01-release-reset/evidence.md) |

## 依赖

```mermaid
flowchart TD
    P["已确定的全新安装与版本策略"] --> D["当前文档"]
    P --> S["版本、构建与发布入口"]
    P --> R["旧 Release、标签与资产核对"]
    C["截图复制功能与原生合同复验"] --> A["同 SHA 正式候选"]
    G["所有分支进入主干"] --> A
    D --> A
    S --> A
    A --> W["GitHub 切换和公开下载核验"]
    R --> W
    C --> I["Issue #12 已关闭"]
```

原型走查记录保留模拟范围和当时的用户确认状态。正式发行依据真实 Qt 合同结果。截图复制的定量测量曾单独立项，随后由用户取消。[原型走查](../bug-fix_2026-12-01-screenshot-copy/prototype-review.md) · [专项关闭记录](../../rejected/process_2026-12-01-screenshot-copy-benchmark/plan.md)

## 执行与证据

本机负责文档、core、浏览器和发布坐标核对。GitHub Actions 使用固定 Windows 和 Linux runner 构建完整包。正式和开发包共享同 SHA 的并发组，已取消本轮重复的开发包构建，为正式候选释放队列。完整原生包、源码和安装证据以工作流产物为准。

结批记录可定位 GitHub 对象、候选、实际下载和当前方法的改进位置。[结批证据](evidence.md) · [会话复盘](reflection.md) · [长期知识](../../../../notes/index.md)
