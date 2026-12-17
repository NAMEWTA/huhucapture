# 调研记录

以下仅用于比较行为与平台 API，不引入其源码或二进制。新增媒体能力使用仓库已有锁定版本和补丁。

|来源|采用的设计约束|
|---|---|
|[Apple ScreenCaptureKit](https://developer.apple.com/videos/play/wwdc2024/10088/) · [OBS](https://github.com/obsproject/obs-studio/blob/c7d09b945cc7dd2d7484a806ee3868b22cb9ab73/plugins/mac-capture/mac-sck-common.m)|分开处理快照与流。明确流停止、缓冲生命周期、内容过滤和音频分轨。|
|[QuickRecorder](https://github.com/lihaoyun6/QuickRecorder/blob/e82051787f013ec2e811fcceab2d7de80e9d4dbe/QuickRecorder/RecordEngine.swift) · [Nonstrict 示例](https://github.com/nonstrict-hq/ScreenCaptureKit-Recording-example/blob/5387e82340d961302cef4550178e211fd7f49d22/Sources/sckrecording/main.swift)|录制需要处理静止画面、时间基准、Retina 物理尺寸和结束排空。复用现有 mux 与检验服务。|
|[Flameshot](https://github.com/flameshot-org/flameshot/blob/b7919345ab5bc48651cbd5a5b6acc525f298ec5d/src/utils/screengrabber.cpp) · [Qt macOS](https://doc.qt.io/qt-6/macos.html)|Qt 负责编辑和呈现，显示器 ID 与原生像素换算放在平台层。|
|[QHotkey](https://github.com/Skycoder42/QHotkey/blob/4e3a244d87f1f7e741e1395f2ffe825f3a8ada45/QHotkey/qhotkey_mac.cpp)|用系统热键注册检测冲突，避免持续监听用户键盘。|
|[FFmpeg VideoToolbox](https://github.com/FFmpeg/FFmpeg/blob/946fcce07b6dcd0331c8cc609192aeff5e1924f8/libavcodec/videotoolboxenc.c)|在固定 FFmpeg 配置上启用硬件 H.264。保留现有 x264 能力并验证不可编码尺寸。|
