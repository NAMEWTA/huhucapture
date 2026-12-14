# 本轮交付与归档

2026-12-02 将自 `b66f3a450b15c22ae030a0a207b420609406d2a7` 开展、已合入 `aba717d258a3ddc5700eaf7d748596c95008e2c9` 的优化归档。原目录中的规格、证据、未完成目标与实验脚本均保留，随迁移修复相对链接和包体实验入口。当前版本的发行资产以正式同源流程和 GitHub Release 为准。[集成审查](review.md) · [发版说明](../../../../../../../releases/v0.0.2.md)

- 同输入的马赛克处理为 1.57×，长图模型为 2.03×–2.51×。1280×720 长图首帧保留容量减少 60%。1920×1080 桌面的 252×190 DXGI 录制 staging 有效容量减少 97.7%。整机启动和工作集结论采用独立样本。[前后对照](plan.md)
- Windows 应用在两个真实选区观察五种动作的首次呈现。九种工具和相关编辑输出中，基线和候选生成的 15 个 PNG 逐文件一致。核心预设通过 45 项，窗口、服务和包的证据分别记录。[产品旅程](evidences/05-journeys.md) · [选区放置](evidences/06-selection-placement.md)
- 31 项符号义务、真实 C++ 有限域与六组受控差错均有运行记录。表中保留每项性质与当前代码、环境假设和剩余义务的对应。[证明结果](evidences/04-invariants.md) · [不变量台账](invariants.md)
- 整机 50% 和 100 倍目标仍属探索目标。相同 SDK 的 Windows 开发 ZIP 对照增加 0.013%。物理混合 DPI、真实 Wayland 桌面及双机 LAN 仍待对应环境的实测。[开发包](evidences/03-distribution.md) · [覆盖边界](evidences/05-journeys.md)

长期维护按现行代码与验证指南执行。会话经验与绘画历史的维护边界已有索引。[会话复盘](reflection.md) · [编辑历史](../../../../notes/context/editor-history.md)

## v0.0.2 正式发行

GitHub 于 2026-12-02 12:44:31（UTC+08:00）将提交 `5c5c509b39e24394a6324c7886ac52daf03b262b` 发布为最新稳定版 `v0.0.2`。同源 Qt、LocalSend 和视频专项验证通过。正式候选通过两平台的实际安装、重装、卸载及四种候选包的生产 Qt 关于页下载，正式聚合制品 ID 为 `15570979798`。[正式候选](https://github.com/NAMEWTA/huhucapture/actions/runs/46790460473) · [发布运行](https://github.com/NAMEWTA/huhucapture/actions/runs/46811770664) · [公开发行](https://github.com/NAMEWTA/huhucapture/releases/tag/v0.0.2)

发布后回读 GitHub 的 14 项资产，对照 SHA-256 校验文件，并实际下载四种公开安装包，复核每份包的长度和 SHA-256。下表比较两个稳定版的实际下载字节。[v0.0.1 清单](../process_2026-12-01-release-reset/source/release-manifest.json) · [v0.0.2 清单](source/release-manifest.json) · [SHA256SUMS](source/SHA256SUMS.txt)

| 安装包 | v0.0.1 字节 | v0.0.2 字节 | 变化 |
| --- | ---: | ---: | ---: |
| Windows 安装器 | 20,563,400 | 20,562,689 | −0.0035% |
| Windows ZIP | 36,043,563 | 36,049,025 | +0.0152% |
| Linux DEB | 42,495,542 | 42,504,470 | +0.0210% |
| Linux AppImage | 56,810,256 | 56,830,736 | +0.0360% |

首次候选的 Ubuntu 来源采集在 `libssl3t64:amd64` 版本 `3.0.13-0ubuntu3.17` 上失败。官方响应同时含一个待发布条目和两个已发布条目，三者均指向构建 `33979328`。修复后采集和打包复验共用同一判定，原始响应完整保留，已发布或历史发布条目仍须唯一绑定实际构建和包字节。两个针对性测试由失败转为通过，保留的真实响应成功重放，修复后的正式候选也通过相同门禁。[首次候选](https://github.com/NAMEWTA/huhucapture/actions/runs/46774901946/job/143102886740) · [来源核验规则](../../../../../../../docs/native-source-materials.md#ubuntu-原始构建记录) · [回归测试](../../../../../../../tests/launchpad_build_records_tests.py)
