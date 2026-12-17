# 08 长截图

[任务](../tasks/08-scroll-capture.md) · [环境与记录位置](../progress.md)

手动模式变更自绘页面两次，真实区域采集和共享拼接输出逐像素比对通过。未发送自动滚轮，未切换辅助功能权限。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
QT_QPA_PLATFORM=cocoa "$bin/screen_capture_tests" --mac-region-only
```

日志　mac-real.log
