# 10 视频与音频

[任务](../tasks/10-mp4-recording.md) · [环境与记录位置](../progress.md)

自绘小区域排除遮挡控件。43 帧 MP4 提交并完整解码，视频和合成 AAC 均为 1.500 秒。16384×64 触发 x264 回退，封面最短边保留 1 px。混音、漂移、取消及溢出使用合成 CoreMedia 输入。真实麦克风与系统音源待验收。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
QT_QPA_PLATFORM=cocoa "$bin/macos_recording_probe"
```

日志　mac-real.log、timelines.log、release-final.log
