# Qt 正式候选的本地下载中断

Windows 本机通过 `gh run download` 获取大型正式聚合时曾遇到 `unexpected EOF`。候选构建、安装和整包验证当时已经成功。本机断流导致发布监控退出，远端发布工作流尚未调度。[当时的候选和复验](../../archive/changes/implemented/process_2026-12-01-release-reset/evidences/02-formal-candidate.md)

1. 回读候选工作流和聚合制品的状态。记录来源提交 SHA、候选运行 ID 与未过期制品的 ID。若已启动发布，也回读该发布运行和对应的 Release ID。[正式发布准入](../../../../../.github/workflows/qt-release.yml)
2. 如果本机只需预检清单，通过该制品的 GitHub REST 下载入口获取 ZIP 目录与所需条目。使用 HTTP 字节范围时核对 `206`、`Content-Range` 和返回长度，再核对 ZIP 条目的完整性。保存原始 `release-manifest.json` 和 `SHA256SUMS.txt`，并记录同一制品的身份。范围读取只覆盖选中的条目。
3. 让正式发布工作流从该候选运行下载并验证完整聚合，再由发布器核对全部上传资产。若本机监控提前退出，按原运行 ID 回读进度。发行已公开时，带上候选 SHA 运行公开包校验并取得回执。[发布器](../../../../../scripts/publish-qt-release.py) · [公开安装包复核](../../../../skills/dev-verify-public-release/SKILL.md) · [切换验收](../../archive/changes/implemented/process_2026-12-01-release-reset/evidences/03-cutover.md)

2026-12-01 在提交 `7b0d1ca` 的正式发行中实测该恢复路径。
