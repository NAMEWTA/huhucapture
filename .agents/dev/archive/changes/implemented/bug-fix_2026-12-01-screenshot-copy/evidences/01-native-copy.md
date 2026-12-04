# 01 原生复制证据

Qt 复验通过。旧 Wayland 运行的失败发生在外层脚本计数，探针用真实输入完成 7 步并以 0 退出。修正见提交 `2083239`。候选 SHA `6cf336b` 的 Linux Debug 和 Release 真实 Wayland 剪贴板步骤均成功，Windows Qt 合同 job 与共享合同也成功。[失败运行](https://github.com/NAMEWTA/huhucapture/actions/runs/46351517251) · [成功复验](https://github.com/NAMEWTA/huhucapture/actions/runs/46599705964) · [票据](../tasks/01-native-copy.md)

上一轮同一文件树的正式候选已通过双平台四种包的实际安装与 Qt 关于页下载。首次在合并后的主分支重跑本地 `core` 45 项全过。本机未找到固定的 Qt 6.12.1 SDK，同机性能单独留证。[上一轮候选](https://github.com/NAMEWTA/huhucapture/actions/runs/46599722741) · [本轮正式候选](../../process_2026-12-01-release-reset/evidences/02-formal-candidate.md)
