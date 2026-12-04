---
name: dev-verify-public-release
description: 在 huhucapture 正式发布后或回查历史版本时，核对 GitHub 公开标签、来源提交、资产清单和四种安装包的真实字节。适用于发行验收、下载中断后的复核及归档回执。
---

# 核对公开发行的安装包

从正式候选运行或 Change 的发行记录取预期标签和完整提交 SHA。文档提交可以使当前 `main` 领先发行标签。若在中断后接手，先按原运行 ID 回读 `gh run view <run-id> --repo NAMEWTA/huhucapture --json headSha,status,conclusion,url`，分清候选、发布工作流和公开下载各自完成到了哪一步。已有公开发行即可检验下载。

在仓库根运行[校验脚本](scripts/verify.py)。需要 Python 3.11+、Git 和能读取 GitHub 的 `gh`。下面的 PowerShell 变量分别取自任务指定的标签、经候选验证的提交和本次下载目录。

```powershell
python .agents/skills/dev-verify-public-release/scripts/verify.py $tag --source-commit $sourceCommit --download-to $downloadDir --expect-latest
```

- 验收刚发布的最新版时保留 `--expect-latest`。按标签复核历史版本时省略它。
- `--download-to` 将 Windows 安装器、便携 ZIP、Linux DEB、AppImage 和两份校验文件下载到新的或空的目录。过程文件放在仓库的 `temp/dev/` 下。
- 已有六个完整原件时，把 `--download-to` 换为 `--from-downloads`。脚本重新读取 GitHub、计算本地字节摘要并检查包头。若下载中断，可用 `gh release download $tag --repo NAMEWTA/huhucapture --pattern $assetName --dir $downloadDir` 补齐缺失的原件。已有同名文件校验失败时，用新目录取得原件，保留出错样本。

成功时标准输出给出 JSON 回执，含 Release ID、来源 SHA、核验时间、公开资产数及四包的长度和 SHA-256。`byteSource` 标记本次重新下载或从磁盘复核。程序用公开校验文件逐项核对全部上传资产的 GitHub 摘要，实读并散列四个安装包和两份校验文件。

收尾时把回执结论、正式运行链接以及两份原始校验文件带回 Change。安装、卸载及两平台生产 Qt 关于页下载的证据取自同一提交的正式候选。若校验命令非零退出，保留错误、标签及当时的运行 ID，按实际失败阶段接续。
