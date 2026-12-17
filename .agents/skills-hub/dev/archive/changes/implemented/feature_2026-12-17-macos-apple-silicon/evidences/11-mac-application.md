# 11 应用装配

[任务](../tasks/11-mac-application.md) · [环境与记录位置](../progress.md)

修正销毁主实例时由服务器同步删除信号发送者导致的崩溃。转移已关闭套接字所有权后延迟销毁。IPC、应用生命周期、语言、DMG 标记与清单缺件拒绝通过。未在线更新。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
ctest --preset qt-application-macos-release -R "qt_single_instance|qt_application|qt_updates|translation"
```

日志　debug-final.log、release-final.log
