# 截图贴屏验收

框选工具栏的图钉会把实际选区交给现有贴图窗口。Linux X11 完整应用验证了切换到另一应用后贴图仍置顶、鼠标拖动、`Esc` 关闭，以及随后再次截图和复制。

本地功能验证使用 `7a36cb1bcb39f3abbb256ff58da9a9c7bf926ef2` 加本 Change 的实现。该验证的构建版本为 `0.0.2`。`v0.0.3` 的发行业务验收取自绑定到发行提交的正式候选及公开资产核验。

本地实测范围和命令见[任务验收报告](evidences/01-pin-toolbar.md)，源码复核见[复核记录](review.md)。

## v0.0.3 正式发行

GitHub 于 2026-12-02 20:21:47（UTC+08:00）将提交 `94dae5bd8ebf627f890d4d5c03fdf3598aa8e9eb` 发布为最新稳定版 `v0.0.3`。Qt、LocalSend 和视频验证均通过，同源候选完成两平台生产应用、安装生命周期与四种候选包的 Qt 关于页下载检查。正式聚合制品 ID 为 `15602373427`。[正式候选](https://github.com/NAMEWTA/huhucapture/actions/runs/46848506054) · [发布运行](https://github.com/NAMEWTA/huhucapture/actions/runs/46879846891) · [GitHub Release](https://github.com/NAMEWTA/huhucapture/releases/tag/v0.0.3)

2026-12-02 20:23:17（UTC+08:00）重新下载 Windows 安装器、便携 ZIP、Linux DEB、AppImage 和两份校验文件。所有公开安装包的长度与 SHA-256 匹配，14 项资产通过公开校验清单核对。Release ID 为 `466264586`。[发行清单](source/release-manifest.json) · [SHA256SUMS](source/SHA256SUMS.txt)

2026-12-02 按功能变更归档，保留最初任务、执行证据和复核记录。原路径为 `.agents/skills-hub/dev/changes/2026-12-02-screenshot-pin`。
