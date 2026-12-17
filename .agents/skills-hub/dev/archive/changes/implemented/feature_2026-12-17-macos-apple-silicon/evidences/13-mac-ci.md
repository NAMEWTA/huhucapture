# 13 持续集成

[任务](../tasks/13-mac-ci.md) · [环境与记录位置](../progress.md)

两种配置各 94/94。工作流 YAML 已在本机解析，两套构建和无测试包已在 M5 运行。未向 GitHub 推送或触发远程执行，两个 runner 的实际结果未知。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
ctest --preset qt-application-macos-debug -j3 && ctest --preset qt-application-macos-release -j3
```

日志　debug-final.log、release-final.log、product-final.log
