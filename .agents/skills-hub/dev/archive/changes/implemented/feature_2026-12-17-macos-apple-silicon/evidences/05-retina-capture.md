# 05 显示器和截图

[任务](../tasks/05-retina-capture.md) · [环境与记录位置](../progress.md)

实际桌面 2940×1912，50 次读回均见正确的自绘测试色块。独立 SCStream 区域 160×128 每像素一致。负坐标、旋转、缝隙及混合倍率使用模拟布局，缺外接实体屏。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
QT_QPA_PLATFORM=cocoa "$bin/screen_capture_tests" --mac-snapshot-benchmark
```

日志　snap.log、mac-real.log
