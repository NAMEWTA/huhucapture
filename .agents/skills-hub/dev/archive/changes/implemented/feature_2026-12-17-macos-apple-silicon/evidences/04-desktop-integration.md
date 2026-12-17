# 04 桌面服务

[任务](../tasks/04-desktop-integration.md) · [环境与记录位置](../progress.md)

真实 Carbon 注册、冲突、设置失败回滚、挂起、恢复和关闭通过。具名 NSPasteboard 的 PNG、Unicode 文本及文件 URL 经写入进程退出后仍可读取。未测试真实登录、废纸篓和全局按键触发。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
QT_QPA_PLATFORM=cocoa "$bin/macos_shortcut_tests"
```

日志　mac-real.log、release-final.log
