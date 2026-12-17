# 06 编辑、钉图与导出

[任务](../tasks/06-editor-output.md) · [环境与记录位置](../progress.md)

共享标注与导出、编辑、钉图和 QR 合约通过。修正原生滚动区最小尺寸挤压 84×68 小图钉的问题。未以实际双屏做手工往返。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
ctest --preset qt-application-macos-release -R "annotation|editor|capture_placement|mixed_dpi|qr|media_workspace"
```

日志　debug-final.log、release-final.log
