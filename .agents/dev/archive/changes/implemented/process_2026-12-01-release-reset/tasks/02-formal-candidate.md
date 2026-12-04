# 02 构建并核验正式候选

前置条件包括合并后的 canonical `main` SHA、发布入口、当前文档，以及准备在本次发行的原生复制代码和测试。[分支合并](00-merge-branches.md) · [发布入口](01-release-contract.md) · [当前文档](../../process_2026-12-01-docs-refresh/spec.md)

- 在 `qt-application.yml` 显式调度 `release_candidate=true`。核对 `fixtures`、`linux`、`windows`、`legacy-mp3-linux` 和 `aggregate` 五个 job。
- 核对同源 Qt、LocalSend 聚合与视频验证。核对两个原生 job 的实际 About 下载、安装测试、来源材料和聚合归档。
- 在聚合 job 中用 `scripts/publish-qt-release.py verify` 检查整份正式 aggregate、源 SHA、版本声明和包名。切换时以准确的 run ID、artifact ID 和原始清单为依据。正式发布工作流再次读取并验证整份 aggregate。

[验收报告](../evidences/02-formal-candidate.md)
