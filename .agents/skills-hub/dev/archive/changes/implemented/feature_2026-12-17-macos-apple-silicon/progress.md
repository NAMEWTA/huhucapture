# 集成状态

## 2026-12-17 阶段归档

`feature` · `implemented` · 原目录 `.agents/skills-hub/dev/changes/2026-12-17-macos-apple-silicon/` · 归档目录 `.agents/skills-hub/dev/archive/changes/implemented/feature_2026-12-17-macos-apple-silicon/`

按用户要求归档 Apple Silicon 原生适配和[本机开发包](evidences/12-mac-package.md)。开发包沿用当时的 v0.0.2 版本，临时签名。实机矩阵、性能和稳定性仍待验收。本阶段未交付正式 Mac 发行包。

复盘将[单实例回调与套接字寿命](../../../../notes/errors/qt-ipc-lifetime.md)和[探针计时边界](../../../../notes/context/performance-acceptance.md)纳入项目知识。单机测量值只保留在证据中。归档时修正指南链接。

实施与复测命令见 [macOS 指南](../../../../../../../docs/macos.md)。本机原始日志位于仓库根目录 `temp/skills-hub/dev/2026-12-17-macos-apple-silicon/`，不随 Git 分发。

## 本机验证

- M5、16 GB、macOS 26.6.2、Apple Clang 21。核心 44/44，Debug、Release 和 RelWithDebInfo 各 94/94。平台限定的 ELF、Debian、X11、Windows 探针不在 Mac 上执行。另以 BUILD_TESTING=OFF 装配应用，检查临时签名、架构、最小部署版本、链接依赖、安装标记及磁盘映像。
- 实机使用已授权的测试进程和自绘图案。原生屏幕读回、手动滚动拼接、真实 GIF 和 MP4、合成音轨、原生热键注册与跨进程具名剪贴板通过。没有修改通用剪贴板、登录项和系统权限。应用首次运行可能另需授权。
- 50 次内存快照 P95 44.90 ms，4K 合成图案编码 71.79 fps。性能指标分母和未测边界见 [14](evidences/14-performance-stability.md)。

## 待验收

- GitHub macOS 15/26 作业、Windows/Linux 原机回归与跨平台历史媒体兼容。
- 首次授权、拒绝及撤回、真实系统声和麦克风、自动滚动、实体混合倍率双屏、热插拔、锁屏、睡眠唤醒、后台热键触发、Finder、废纸篓和真实登录。
- 端到端交互 P95、4K 采集丢帧、长时同步、循环内存和资源泄漏。未完成以上验收，不进入正式发布。

## 票据报告

- [01 构建与标准库兼容](evidences/01-arm64-core.md)
- [02 文件发布与持久性](evidences/02-darwin-storage.md)
- [03 固定 Qt、Rust 和媒体依赖](evidences/03-mac-dependencies.md)
- [04 桌面服务](evidences/04-desktop-integration.md)
- [05 显示器和截图](evidences/05-retina-capture.md)
- [06 编辑、钉图与导出](evidences/06-editor-output.md)
- [07 实时采集](evidences/07-live-capture.md)
- [08 长截图](evidences/08-scroll-capture.md)
- [09 GIF](evidences/09-gif-recording.md)
- [10 视频与音频](evidences/10-mp4-recording.md)
- [11 应用装配](evidences/11-mac-application.md)
- [12 开发应用和磁盘映像](evidences/12-mac-package.md)
- [13 持续集成](evidences/13-mac-ci.md)
- [14 性能与稳定性](evidences/14-performance-stability.md)
