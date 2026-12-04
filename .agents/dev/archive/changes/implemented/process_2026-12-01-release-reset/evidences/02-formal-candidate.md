# 02 正式候选证据

合并后 `7b0d1ca8dacab5f1aee251452652959eb6f3f5fd` 的正式候选、Qt、原生聚合和视频验证均已通过。两个平台成功运行四种实际包的安装、同版本重装、卸载与 Qt 关于页下载。Actions 产出的正式 aggregate ID 为 `15490938311`，其中原始 `release-manifest.json` 的 SHA256 为 `4d8bf0bc82bb278fe0271141938136c8c95b4b0b1d0ebcec8a11cc4a61a27fcf`。[正式候选](https://github.com/NAMEWTA/huhucapture/actions/runs/46635341086) · [Qt 验证](https://github.com/NAMEWTA/huhucapture/actions/runs/46635322163) · [原生聚合](https://github.com/NAMEWTA/huhucapture/actions/runs/46635322165) · [视频验证](https://github.com/NAMEWTA/huhucapture/actions/runs/46635322164) · [票据](../tasks/02-formal-candidate.md)

归档时回读 GitHub Actions 元数据，该聚合的 digest 是 `sha256:20bfdce8e648154c4955434ef0a121a2b71cb53ca42895f45092c2ca360473af`。

先前 `6cf336b` 的完整正式候选、实际安装、About 下载和整份聚合验证已通过。该次本机下载 1.58 GB 聚合时遇到 `unexpected EOF`，本机原日志位于 `temp/dev/2026-12-01-release-reset/release-watch.log`。用旧候选验证 HTTP 字节范围读原 ZIP 清单可行后，在新合并提交的正式候选上采用此方法预检。Actions 下载并验证该提交的整份聚合。[上一轮正式候选](https://github.com/NAMEWTA/huhucapture/actions/runs/46599722741) · [下载故障处理](../../../../../notes/errors/qt-release-candidate-download.md)
