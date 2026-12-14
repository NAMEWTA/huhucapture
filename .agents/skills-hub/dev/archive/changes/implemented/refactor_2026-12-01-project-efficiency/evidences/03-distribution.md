# 发行包字节和兼容性实验

v0.0.1 四包的长度与 SHA256 均与保存在仓库的发行清单相符。[基线与目标](01-baseline.md)

Windows 便携包中有 1,299 个文件，展开 160,131,078 B，成员压缩数据合计 35,800,231 B。占用最大的单项依次有 `huhucapture.exe` 7,356,661 B、Qt6Gui 4,151,419 B、Qt6Core 3,708,881 B、Qt6Widgets 2,909,067 B。以展开内容 SHA256 分组，124 组有重复路径，按本包的条目顺序计算，可重复的压缩字节为 4,439,098 B（整包的 12.32%）。其中有两条路径指向相同 Qt SPDX 内容。路径被分发清单、来源或许可使用，保留各原始成员。即便算术上消除所有这些重复字节，也未达到 50%。

| 相同载荷 | 下载字节 | 观察 |
| --- | ---: | --- |
| 原始正式 ZIP | 36,043,563 | Python DEFLATE level 9 |
| 局部实验 ZIP | 34,412,131 | 7-Zip 21.05，标准 Store/Deflate，少 1,631,432 B（4.53%） |

实验核对每个成员名称、尺寸、SHA256 及 ZIP 修改时间；Windows .NET ZipFile 独立解包后再次比对全部文件。此制品包含正式版的原始二进制，散列 `2e6d0c75852a2426b6ab31109ec433c97b5434b168a7aff3c6eb18fcac126a2d`。本机 bsdtar 3.8.9 在正式 ZIP 和试验 ZIP 上都报告两个文件名不可读；本机这一读取方式的跨语言兼容性仍待核对。正式压缩器的替换还需同源生产者记录、旧系统解包、更新时间戳/文件属性及完整用户安装旅程。Setup、DEB 与 AppImage 各自保留独立的大小实测项。

生产打包的另一项改动已落在 `zip_tree → verify_zip`。原来 CRC 全量解压一次，再解压全包算 SHA256；现在每个条目读到 EOF 的同一次读取完成两种校验，清单还核对成员数量以排除同名重复。写前源清单、压缩级别、独占创建及末尾源树复核沿用原约束。异常 CRC、空成员、同名及 SHA256 不符均有回归用例。[打包源码](../../../../../../../../scripts/package-qt.py) · [回归用例](../../../../../../../../tests/package_metadata_tests.py)

同一实际 ZIP 的暖缓存读回做 7 组交错对照，双读中位数 1,269.1 ms（1,192.5–1,315.8），单读 679.2 ms（618.6–760.5），读回阶段 1.87×，减少一次 160,131,078 B 的解压输出。双读对照在同样的强校验前额外执行原 testzip，未计入压缩写入或安装时间。

另以这次同配置同工具链的 Windows 开发构建比较真正的应用主程序。RelWithDebInfo 的基线 EXE 为 24,458,752 B，候选为 24,460,288 B，多 1,536 B；同机对单个 EXE 作原始 DEFLATE level 9 分别为 7,942,195 B 与 7,943,259 B，多 1,064 B。完整公开载荷的重压缩收益和工作树程序尺寸须分别计入。此结果保留了构建目录和链接元数据可能造成的差异，四种正式候选包仍需各自构建并实际安装。[构建与运行](05-journeys.md)

```powershell
$assets = 'temp/dev/2026-12-01-release-reset/public-install-assets'
python .agents/dev/archive/changes/implemented/refactor_2026-12-01-project-efficiency/bench/packages.py $assets --seven-zip D:/Software/7-Zip/7z.exe --powershell (Get-Command powershell).Source --verify-runs 7
python tests/package_metadata_tests.py -v
```

[可复跑实验](../bench/packages.py)。传入包含四份原始 v0.0.1 资产的目录。指定 `--output` 会排他创建核对后的实验 ZIP。原始结果与实验包在仓库根 `temp/dev/2026-12-01-project-efficiency/packages-dotnet.log`、`temp/dev/2026-12-01-project-efficiency/packages/`。
## Windows 开发打包复验

用真实 `qt-application-windows` 构建安装 Runtime 和 Symbols，以锁定的 NSIS 3.11 和仓库原生打包入口执行 `package --development`。准备、载荷审计、符号配对、ZIP CRC 与 SHA256 读回、组装清单均通过。原件及日志位于 `temp/dev/2026-12-01-project-efficiency/candidate-windows`。

| 开发包 | 字节 | SHA256 |
| --- | ---: | --- |
| Windows setup | 28,133,687 | `09ca709298aeaa48f9b00db9caae4fd9c3d465eba14c90a31b873cc982ffc3f0` |
| Windows ZIP | 41,617,563 | `7fb517acb37ab3cd6e154b39e3a131c09dc285edeb470883830fd5f84fde3265` |

开发 ZIP 有 477 个条目，公开原件有 1,299 个。开发 SDK 自动部署的 `dxcompiler.dll` 单项增加了 10,383,623 个 ZIP 压缩字节，两包的许可与 SDK 物料树也不同。这里记录开发打包及验证的实际结果。同物料收益以既有重压缩试验为依据，正式四包仍需运行固定来源的两平台工作流。当前保留 Qt 自动部署及原有压缩格式。

该开发 ZIP 通过原生 `portable_zip()` 旅程。实际解包到中文路径、启动正式 EXE、完成原生截图拖选及关闭、用相同 ZIP 覆盖后重复运行、按受检清单移除程序文件。设置、独立文本及 PNG、MP4 用户样本的字节和摘要均保留。该开发 setup 完成了打包和载荷审计。真实 setup 安装生命周期另由 Windows CI 在独立宿主运行。[安装验收入口](../../../../../../../../scripts/test-qt-installation.py)

另从基线和最终候选分别重建并安装 Runtime，用同一 Qt SDK、运行库、许可、符号配置和正式便携 ZIP 编码入口对照。基线为 41,572,275 B，候选为 41,577,642 B，增加 5,367 B（0.013%）。两包都通过清单与逐成员读回。存档为 `temp/dev/2026-12-01-project-efficiency/package-paired-dev`，与正式发行体积分开。
