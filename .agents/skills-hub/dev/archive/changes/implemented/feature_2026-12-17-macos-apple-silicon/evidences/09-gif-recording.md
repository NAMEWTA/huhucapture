# 09 GIF

[任务](../tasks/09-gif-recording.md) · [环境与记录位置](../progress.md)

自绘 256×192 区域，真实 GIF 取得 23 个新帧、提交 24 帧、解码 7 帧。gifski 可以合并相近画面。共享 GIF 合约通过，未进行六轮长录。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
QT_QPA_PLATFORM=cocoa "$bin/macos_recording_probe"
```

日志　mac-real.log、release-final.log
