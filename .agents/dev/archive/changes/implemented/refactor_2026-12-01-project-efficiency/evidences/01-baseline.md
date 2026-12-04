# 版本、宿主和计量边界

已核对源码与 v0.0.1 的四个包。工作树基准为 `b66f3a450b15c22ae030a0a207b420609406d2a7`，正式包内 sourceCommit 为 `7b0d1ca8dacab5f1aee251452652959eb6f3f5fd`。两者在 src、third_party、build、scripts、CMake、Lang、assets 与 resources 上无差异。候选是本 Change 的工作树，正式包只标识其原始构建。[已发布清单](../../process_2026-12-01-release-reset/source/release-manifest.json)

| 具体负载或包 | 基线 | 首阶段通过线 | 100× 通过线 |
| --- | ---: | ---: | ---: |
| Windows setup | 20,563,400 B | ≤10,281,700 B | ≤205,634 B |
| Windows 便携 ZIP | 36,043,563 B | ≤18,021,781 B | ≤360,435 B |
| Linux DEB | 42,495,542 B | ≤21,247,771 B | ≤424,955 B |
| Linux AppImage | 56,810,256 B | ≤28,405,128 B | ≤568,102 B |
| 1280×720 长图模型首帧 | 9,216,000 B | ≤4,608,000 B | ≤92,160 B |

单独一张必须保留的 1280×720 BGRA 首帧已有 3,686,400 B；在当前连续 BGRA 输出契约下，此场景启动容量的理论最大缩减倍数为 2.5×。工作区版本达到了该场景的下界。桌面等待及处理时延须从实际入口测量。[像素比较](02-pixel-paths.md)

宿主为 Windows x64 10.0.26300、Intel Core i7-12700（20 个逻辑处理器）、68,391,653,376 B 物理内存。运行时记录到其他进程负载，未锁 CPU 频率、电源模式或亲和性。CMake 4.4.1、核心预设为 WinLibs GCC 16.1.0；时序比较用同一 MSVC 19.44.35228 x64 的 `/O2 /MD /DNDEBUG`。Qt 组件使用项目锁定的 6.12.1 MSVC2022_64。WSL 未安装。

初始 `cmake --preset core`、`cmake --build --preset core --parallel 2`、`ctest --preset core -j 2` 通过 45/45。新增 Change 另行保存实现、源码采样程序和复核结果，既有截图复制专门计划仍可独立追踪。
