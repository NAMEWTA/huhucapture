# 07 实时采集

[任务](../tasks/07-live-capture.md) · [环境与记录位置](../progress.md)

实际区域读取、控件快照失效、流停止后已持有像素有效。离线测试覆盖预取消和无效请求。锁屏、设备切换和长期运行另验。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
QT_QPA_PLATFORM=cocoa "$bin/screen_capture_tests" --mac-region-only
```

日志　mac-real.log、release-final.log
