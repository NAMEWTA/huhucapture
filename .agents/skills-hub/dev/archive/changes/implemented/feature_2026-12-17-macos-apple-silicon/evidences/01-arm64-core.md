# 01 构建与标准库兼容

[任务](../tasks/01-arm64-core.md) · [环境与记录位置](../progress.md)

44/44。Apple libc++ 共享快照读写、帧几何、QR 解码、更新策略通过。Linux 专属 ELF 与 Debian 用例按平台筛选。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
cmake --preset core && cmake --build --preset core --parallel 3 && ctest --preset core -j3
```

日志　core-final.log
