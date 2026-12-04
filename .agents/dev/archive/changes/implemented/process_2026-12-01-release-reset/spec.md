# 重置正式发行到 v0.0.1

让 GitHub Releases 只提供新版 `v0.0.1`，四种完整包、清单和对应源码绑定同一个验证过的 `main` SHA。

## 产品决定

2026-12-01 用户明确答复“无需任何迁移，无需保留数据，你就当重新发布”。Windows 和 Linux 按全新安装交付。安装验收以空白用户环境起步。按当前 SemVer 检查，已安装更高版本的用户需要通过发行页手动下载。应用现有文件操作按其各自的合同执行。

旧的公开更新桥曾要求目标版本高于其自身版本，且正式发版依赖其公开标签和原 EXE。重新编号后由两个本机 Qt 关于页测试覆盖真实完整包的下载，各平台继续验证实际安装、包内依赖和对应源码。

## 同源候选

1. 唯一版本源 `build/version.json` 为 `0.0.1`，用版本脚本生成 `VERSION` 与 Windows props。发版声明与同名说明匹配。[版本源](../../../../../../build/version.json) · [发布声明](../../../../../../releases/publish.json)
2. 在同一 SHA 取得 Qt Debug/Release、Rust/LocalSend 原生聚合、视频和正式双平台应用工作流的通过结果。实际候选必须通过 Windows 安装器、便携 ZIP、Linux DEB 和 AppImage 的安装、同版本重装、卸载，以及生产 Qt About 下载。
3. 平台资产、源档案、符号、build-info、`release-manifest.json` 和 `SHA256SUMS.txt` 进入同一 aggregate。发布前验证实际字节与构建身份。Launchpad 收集失败时保留原始证据并阻断候选。

## 切换边界

GitHub 对象按 Release ID、tag ref 和原 SHA 三者绑定。快照中的旧资产共 44 项。相同名称的旧 `v0.0.1` 和新 Release 属于两个不同对象。先通过同源门槛并记录旧对象及资产哈希，再释放同名旧 tag。新版成为 latest 并核对文件后，清理其余旧对象。

| 旧标签 | Release ID | 原标签提交 | 上传资产数 |
| --- | --- | --- | --- |
| `v0.0.1` | 456350146 | `839d5bf79bb2ae16cef642ca4b37972c9cdcda87` | 5 |
| `v0.0.2` | 456409992 | `2047be0f38523ce7cc2c9561e132a82bf5b8eed8` | 5 |
| `v0.0.3` | 456446032 | `15f7067ffc467884da1dbd8be1fbdcb62c4e21bf` | 5 |
| `v0.0.4` | 456477086 | `89e4d5bd8f877d16835bca128379332fd71d6f00` | 5 |
| `v0.0.5` | 456582883 | `0efaf45aae1062436da8238814bba17c325fe4d3` | 5 |
| `v0.0.6` | 460175403 | `64a309f671d14011c6372db6cdc6f3b95c8f0894` | 5 |
| `v0.1.0` | 462166968 | `34af8a1495fa70a291bf4cd74f668a03e6f692d1` | 14 |

切换完成须回读正式 Release、latest、仓库标签、原字节及本地标签。[构建](../../../../../../docs/building.md#版本与发行) · [正式聚合](../../../../../../docs/qt-packaging.md#正式聚合与唯一公开入口) · [切换票据](tasks/03-cutover.md)
