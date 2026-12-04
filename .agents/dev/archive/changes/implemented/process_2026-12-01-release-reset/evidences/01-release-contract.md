# 01 发布入口证据

源码与本地验证完成。版本源生成和检查通过。本地 `core` 45 项通过。Ubuntu 材料收集器新增暂时 503 与持续 503 两个用例，先失败后通过。该 Python 测试共 21 项，其中 4 项需要 `dpkg-deb`，在本机跳过。

对已完成的正式 run `46228527049` 实际读取 GitHub Jobs，验证发布准入能定位 Windows 与 Linux 两个 Qt About 步骤及必需的同源工作流。它属于旧 SHA，新版产物仍按下一票重新验证。[实现提交](https://github.com/NAMEWTA/huhucapture/commit/26aa3aa6f7dfe51647d1deb64e85ad4aaff8d760) · [候选验收](../tasks/02-formal-candidate.md) · [票据](../tasks/01-release-contract.md)
