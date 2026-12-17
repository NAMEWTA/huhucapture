# 02 文件发布与持久性

[任务](../tasks/02-darwin-storage.md) · [环境与记录位置](../progress.md)

独占临时文件、并发同名、链接拒绝、保存和历史合约通过。Linux 的链接器 fsync 故障注入未在 Darwin 执行。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
ctest --preset qt-application-macos-release -R "file_commit|qt_media_archive|qt_settings_store"
```

日志　core-final.log、release-final.log
