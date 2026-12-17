# 12 开发应用和磁盘映像

[任务](../tasks/12-mac-package.md) · [环境与记录位置](../progress.md)

无测试入口 Release 应用已生成。构建身份为本地工作区，临时签名与依赖核查、只读挂载和隔离控制请求启动测试通过。DMG SHA-256 为 23dccdbc598d53d7954396967341581234d3681f4998bfdc40304a6d0012a99d。未公证。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
python scripts/package-macos.py --build artifacts/cmake/macos-product --qt "$CMAKE_PREFIX_PATH" --output artifacts/macos
```

日志　product-final.log
