# 换机暂停 · region8 正式对照被中断

> 以下为当时的交接记录。后续结论见[停止决定](review.md#windows-复核与停止决定)和[归档范围](progress.md)。

2026-12-14，wta-ubuntu，UTC+08:00。**目标仍是功能与稳定性不退化前提下整体 1000 倍；未达标，未发布。** 用户本轮要求暂停并推送，不继续旧机长测。新机第一步是核对冻结输入和残片，再独立建立同机基线，不能从第 6 批接着累加。

## 工作树与权威资料

唯一检出为 main。同步后起点 `2f0b7d2b8a185b9d7abab6f5487a3c2a43c89ddb`，阶段提交 `ff0037a`，换机保存开发工具 `9889b22`、代码/测试与进展 `7b11cf0`，之后为本交接及过程包。旧 `backup/main-20261212-d48674b` 是无共同祖先的历史备份，不是 A 端，不合并。原生会话、Qt 安装、依赖、媒体、构建及桌面状态不随 Git 迁移。

先读 [用户范围](brief.md)、[规格](spec.md)、[进度](progress.md)、[计划](plan.md)、[测量](measurements.md)、[审查](review.md) 和 [13 验收清单](tasks/13-integrated.md)。优先核对 [集成报告](evidences/13-integrated.md) 末尾“修正后的复验安排”和“输出刷新修正的构建与回退”。[08](evidences/08-hover.md) 与 [09](evidences/09-region.md) 记录为何要重测。`src/ui/qt/EditorCanvas.{cpp,h}` 修正输出期间多余整幅重绘及控件恢复，`tests/qt/performance/compare.py` 和对应测试负责比较协议。不能拿旧候选成绩代替 region8。

## 原会话与实际停点

旧机 Codex `01a26872-cbfb-7de1-8213-29902dba7962` 行 13、1330、9463、9515 为目标、实施及阶段暂停后继续；行 11335、11371（2026-12-13 04:19–06:09 UTC）为最后进度及工具回读。历史记录中 4K 局部重绘 840 次一致，单条批注复制 20 次的额外整幅重绘由 20 降至 0。既有报告记 Linux 生产 124/124、Qt Debug 与 Release 各 99/99、九档缩放和回退演练通过；不是本次重新执行的测试。

**以磁盘为准：** 最后会话回读时 full-01 刚开始，之后还有输出。旧机 `measures/run-v8-full-1-50.log` 在 2026-12-13 07:04:17 UTC 记录 full-04 完成、05 开始；无 05 完成标记。暂停检查未见仍在该检出运行的计时进程，不恢复旧 PID 或终端。中断原因未确认。

| 旧机 X11 系列 | 磁盘证据 | 处理 |
| --- | --- | --- |
| 13-v8-aa-01…05 | 5 批 × 2 对，每文件 61 行，有摘要 | 同版校准 10 对，不计 A/B |
| 13-v8-full-01…04 | 4 批 × 2 对，每文件 61 行，有摘要 | 仅 8/100 对留有完整批次，不给出最终倍数 |
| 13-v8-full-05 | 8 行，缺完成摘要 | 原样保留，排除，禁止覆盖、拼接或补造摘要 |
| small、tail | 未找到本轮完成批次 | 按原协议分别补齐；note-probe 仅诊断 |

## 可迁移原件与下一步

[过程包](source/pause-20261214.zip) 包含 40 个原件及 SHA256SUMS：冻结清单、源补丁、驱动清单、分批和离线分析脚本、以上 JSONL、输出与日志。保存前在原仓执行冻结清单、驱动清单和 9 份完成批次的 SHA-256 核对通过。原清单使用旧绝对路径；新机从仓库根另解，不覆盖新测目录：

```sh
git status -sb
git log -4 --oneline
old=$(mktemp -d)
unzip -q .agents/skills-hub/dev/archive/changes/implemented/refactor_2026-12-12-performance-1000x/source/pause-20261214.zip -d "$old"
(cd "$old" && sha256sum -c SHA256SUMS)
wc -l "$old"/temp/dev/2026-12-12-performance-1000x/measures/13-v8-{aa,full}-*.jsonl
```

1. 先按 [构建说明](../../../../../../../docs/building.md) 和集成报告检查目标机 CPU、空间、平台、Qt 版本、隔离桌面与录制夹具；旧机长测不代表新机有预留。旧包不含 `basev3`、`region8` 二进制及视频夹具。基于原版和候选重新构建，不在已含改动的 main 重套 `13-v8-source.patch`。
2. 在新的独立目录重建输入、校验行为、冻结路径与摘要，重新核对 `13-v8.sh` 依赖的 `sample` 和隔离环境。若改动驱动、输入或产品，另设版本，旧包只读。X11 主组先 5 批 A/A 再 50 批 A/B，每批 2 对、15 场景；保留全部失败、顺序和重试。另按 13 票复核小文档、尾部与资源稳定性，不将跨机数据拼成一次配对。
3. 回写原报告、进度和审查。Windows、Wayland 同机整套配对、冷热层、全资源和实机输入等仍有缺口；诊断与局部通过不代表整体完成。

## 建议使用的技能与接续提示

使用 dev-handoff 读取 `.agents/skills-hub/dev/archive/changes/implemented/refactor_2026-12-12-performance-1000x/handoff.md`，先报告已校验的批次和新机可复现范围，再用 dev-benchmark、dev-verify 沿原票继续；需要重新评估瓶颈时用 dev-breakthrough。不得把旧会话命令当作新的发布授权。
