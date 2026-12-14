# 03 发布切换证据

通过。GitHub 于 2026-12-01 13:28:44 UTC 发布新 `v0.0.1`，Release ID `464812653`，14 项上传资产。远端 latest、远端 tag、本地 tag 和 `main` 都指向 `7b0d1ca8dacab5f1aee251452652959eb6f3f5fd`。[正式发行](https://github.com/NAMEWTA/huhucapture/releases/tag/v0.0.1) · [发布运行](https://github.com/NAMEWTA/huhucapture/actions/runs/46656375021) · [票据](../tasks/03-cutover.md)

已从公开链接下载四种安装形态和两个校验文件，大小与 SHA256 均匹配原始聚合。正式发布器核对全部 14 项上传资产。公开下载的校验文件原样随本记录保存，其中 `SHA256SUMS.txt` 自身的 SHA256 为 `1a539cce2b8f011e7f4f4cd1f1940386aac82a0fdfd7388f29e18f359a59c017`。[发行清单](../source/release-manifest.json) · [SHA256SUMS](../source/SHA256SUMS.txt) · [正式候选](02-formal-candidate.md)

本机的 CLI 读取出现 EOF，切换时使用 GitHub REST 和 ZIP 字节范围取得原始校验文件。正式发布工作流下载并校验整份聚合，再核对 GitHub 上传结果。公开下载使用 HTTPS 并对实际完整字节计算哈希。

切换前取得并核验 44 项旧上传资产。先移除占用同名标签的旧 `v0.0.1`，再发布新 Release。四种公开包下载核验成功后删除其余旧对象。Git 删除标签时绑定原 SHA。回读确认以下七个旧 Release 和七个旧标签绑定均已移除，GitHub Releases 与远端标签各只剩新版 `v0.0.1`。[切换规格](../spec.md#切换边界)

| 旧标签 | 旧 Release ID | 删除时的标签 SHA |
| --- | --- | --- |
| `v0.0.1` | `456350146` | `839d5bf79bb2ae16cef642ca4b37972c9cdcda87` |
| `v0.0.2` | `456409992` | `2047be0f38523ce7cc2c9561e132a82bf5b8eed8` |
| `v0.0.3` | `456446032` | `15f7067ffc467884da1dbd8be1fbdcb62c4e21bf` |
| `v0.0.4` | `456477086` | `89e4d5bd8f877d16835bca128379332fd71d6f00` |
| `v0.0.5` | `456582883` | `0efaf45aae1062436da8238814bba17c325fe4d3` |
| `v0.0.6` | `460175403` | `64a309f671d14011c6372db6cdc6f3b95c8f0894` |
| `v0.1.0` | `462166968` | `34af8a1495fa70a291bf4cd74f668a03e6f692d1` |

本机过程日志位于项目根下的 `temp/dev/2026-12-01-release-reset/release-after-merge-rest.log`。
