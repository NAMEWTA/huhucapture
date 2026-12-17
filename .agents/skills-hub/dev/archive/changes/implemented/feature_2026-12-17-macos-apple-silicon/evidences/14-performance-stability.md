# 14 性能与稳定性

[任务](../tasks/14-performance-stability.md) · [环境与记录位置](../progress.md)

50 次热采集的中位数 38.768 ms、P95 44.8954 ms、最大值 46.4159 ms，不包含 F1 按键和界面呈现。4K SDR 合成图案 1800 帧编码与收尾耗时 25.0735 s，完整解码 1800 帧。无实时节拍，不能推导采集丢帧率。macos_recording_timeline 连续 10 轮，每轮包含正常与慢速合成源，20 个输出的 H.264 与 AAC 均为 0.800 s。未覆盖 30 分钟同步、120 分钟录制、剪贴板和编辑交互 P95、长期资源曲线及其他系统同机回归。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
HUHUCAPTURE_TEST_4K=1 "$bin/qt_mp4_encoder"
```

日志　snap.log、4k.log、timelines.log
