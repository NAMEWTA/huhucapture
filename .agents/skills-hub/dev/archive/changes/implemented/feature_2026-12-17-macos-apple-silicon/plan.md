# Apple Silicon 实施计划

编号与依赖决定验证顺序。可独立实现的平台模块在应用装配时联验。

|任务|直接依赖|
|---|---|
|[01 构建与标准库兼容](tasks/01-arm64-core.md)|-|
|[02 文件发布与持久性](tasks/02-darwin-storage.md)|01|
|[03 固定 Qt、Rust 和媒体依赖](tasks/03-mac-dependencies.md)|-|
|[04 桌面服务](tasks/04-desktop-integration.md)|01,02,03|
|[05 显示器和截图](tasks/05-retina-capture.md)|01,03|
|[06 编辑、钉图与导出](tasks/06-editor-output.md)|04,05|
|[07 实时采集](tasks/07-live-capture.md)|05|
|[08 长截图](tasks/08-scroll-capture.md)|06,07|
|[09 GIF](tasks/09-gif-recording.md)|02,03,07|
|[10 视频与音频](tasks/10-mp4-recording.md)|02,03,07|
|[11 应用装配](tasks/11-mac-application.md)|06,08,09,10|
|[12 开发应用和磁盘映像](tasks/12-mac-package.md)|11|
|[13 持续集成](tasks/13-mac-ci.md)|12|
|[14 性能与稳定性](tasks/14-performance-stability.md)|13|
