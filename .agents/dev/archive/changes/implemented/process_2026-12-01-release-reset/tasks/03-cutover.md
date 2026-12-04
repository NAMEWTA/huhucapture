# 03 释放旧标签并公开新 v0.0.1

前置是 [02 正式候选](02-formal-candidate.md) 的同源聚合、校验结果和可核对的旧对象快照。GitHub 仓库为 `NAMEWTA/huhucapture`。

1. 回读 remote main、旧 Release ID、资产 SHA256 和所有标签 SHA。验证候选的 formal aggregate。若分支、资产或对象发生变化，先停在无写入的检查阶段，按新的事实核对。
2. 用已核实的旧 Release ID 移除同名旧 Release，用预期 SHA 绑定删除旧 `v0.0.1` ref。确认同名位置空闲。
3. 以精确 SHA 和成功候选 run ID 调度 `qt-release.yml`。等待工作流验证草稿全部资产并设为 latest。
4. 从远端读取新的 Release ID、Source SHA、资产列表及摘要。下载四个完整包和公开清单并核对实际字节。
5. 按 [旧对象清单](../spec.md#切换边界) 移除其余旧 Release、远端标签及仍指向相同旧 SHA 的本地标签。回读 Releases 和 refs，确认只剩新对象。重新读取本地新 tag 和 GitHub latest 的源提交。

同名旧位置释放后若正式工作流中断，先确认是否产生候选 tag、草稿或已成功公开对象。本文第 4 步核对可继续前进的公开状态。若草稿中断，在确认其确属本次运行后依打包指南处理；其他旧对象可继续服务。

[验收报告](../evidences/03-cutover.md)
