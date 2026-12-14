# 截图边界修复与 v0.0.5 发行验收

截图选区四边和角点在亮色、暗色及同色背景可见。竖长区域的工具栏绕开侧边，标记和贴图在原图外显示明暗双线。隔离 X11 的 100% 和 150% 生产应用验证确认拖选、拖动、关闭、继续截图、复制和另存为。核心 45 项、生产相关 13 项、独立 Qt 2 项通过。实际像素、基线复现和手工验证范围见 [功能验收](evidences/screenshot-border.md) · [发行说明](../../../../../../releases/v0.0.5.md)。

## 正式候选与发布

GitHub 将源码提交 `cc91ab800f9775f4e2c2a71e090cb6ec9a1c014d` 发布为最新稳定版 `v0.0.5`，Release ID 为 `467305883`，发布时间为 `2026-12-03T05:44:03Z`。同源正式候选聚合制品 `15690083131` 共 1,586,470,536 字节。Windows 和 Linux 的生产应用、四包安装验证、实际 Qt About 下载、跨平台 MP3 解码及对应源码聚合均成功。[正式候选](https://github.com/NAMEWTA/huhucapture/actions/runs/47020089094) · [独立 Qt](https://github.com/NAMEWTA/huhucapture/actions/runs/47020085421) · [LocalSend 原生聚合](https://github.com/NAMEWTA/huhucapture/actions/runs/47020085329) · [视频验证](https://github.com/NAMEWTA/huhucapture/actions/runs/47020085300) · [正式发布](https://github.com/NAMEWTA/huhucapture/actions/runs/47044439159) · [GitHub Release](https://github.com/NAMEWTA/huhucapture/releases/tag/v0.0.5)

本机 Herdr 等待客户端曾超时，沿原终端恢复等待。GitHub CLI 2.46 缺少分页合并参数，预检中止后先回读确认发布工作流尚未创建，再用上一版已验收的本机只读分页适配沿同一候选恢复预检。

在 `2026-12-03T05:50:09+00:00` 从公开发行下载并核对清单、统一校验文件和全部四个安装包，确认 14 项公开资产的 GitHub 摘要与统一校验文件相符。核对四包的实际字节数、包头及 SHA-256，公开标签、Release 目标和清单均对应同一候选源码，GitHub latest 指向此版本。[发行清单](source/release-manifest.json) · [SHA256SUMS](source/SHA256SUMS.txt)

| 安装包 | 字节 | SHA-256 |
| --- | ---: | --- |
| `huhucapture-v0.0.5-linux-amd64.AppImage` | 56,863,504 | `90f4dd5310f9c9593a3750105188e3a3af086d8fef9ef242c3a6f4c327988d57` |
| `huhucapture-v0.0.5-linux-amd64.deb` | 42,528,198 | `2d5ba6a4317394f9aa4b303a3da3f35669b45053bc551efff1fdbbf4c5441005` |
| `huhucapture-v0.0.5-windows-x64-setup.exe` | 20,591,831 | `70694edbb818b145b63352be9e4751965d4597fe5cd5fe635f12e37f6c512975` |
| `huhucapture-v0.0.5-windows-x64.zip` | 36,082,387 | `8e03d60414ca068dc1280b094518700f6d1eb1292abd668e66f400308764b018` |

该 Change 从 `.agents/skills-hub/dev/changes/2026-12-03-screenshot-border` 按截图边界缺陷修复归档。本机原始日志、虚拟桌面截屏和公开字节验收回执位于 `temp/dev/2026-12-03-screenshot-border/`。
