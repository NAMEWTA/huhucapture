---
name: dev-formal-verify-image-storage
description: 在修改长截图、马赛克、像素预算、历史票据或录制完成条件后，重跑本项目的整数证明、生产 C++ 有限域穷举及可失败的对照检查。
---

# 图像存储、身份与完成条件

从仓库根运行。需要 Python 3.11+、独立环境中的 `z3-solver==4.15.4.0` 及支持 C++20 的编译器。Windows 的 MSVC 请从 x64 Developer PowerShell 运行并传 `--compiler cl`。默认优先使用 `g++`。这些工具只用于开发验证。

```sh
python -m pip install z3-solver==4.15.4.0
python .agents/skills/dev-formal-verify-image-storage/check.py
```

1. 检查 [arithmetic.py](arithmetic.py) 中每个性质的前提可满足，随后要求其反面为 UNSAT。SAT 打印模型，UNKNOWN、超时或矛盾的前提均导致失败。除两个身份计数器使用 BV64 外，模型使用数学整数及任意 byte 数组；有限机器整数的对应依赖显式乘法、容量和索引界限。
2. [check.py](check.py) 从当前源码复制被测文件，在仓库根 `temp/dev/2026-12-01-project-efficiency/proofs` 的私有子目录编译 [exhaustive.cpp](exhaustive.cpp)、[帧平面逐字节参照](planes.cpp)与实际长图测试。每组执行干净实现、受控差错、恢复实现，要求三次分别成功、报出指定差错、再次成功。临时目录于完成后释放。诊断文字和编译失败不能冒充捕获了反例。
3. 检查任一数据所有者、比较公式、初态或同步方式改变时，先复核下表，调整独立性质及差错对照，再推进同步基线。字符串替换找不到唯一位置会中止。若源改动不在本表，检查实际影响到的调用边界。

| 实现与状态 | 可检查承诺 | 假设或范围 |
| --- | --- | --- |
| [PixelBuffer](../../../src/core/PixelBuffer.h)、[MosaicPixels](../../../src/core/MosaicPixels.h) | 乘前守卫、有效字节落在图内，块均值包含 alpha，复制行互不重叠 | 64 位目标，span 拥有正确长度。马赛克穷举宽高各 1–2，四个通道各取 0/255，行填充 0/1，块长 1–3，前后哨兵与非对齐起点。 |
| [ScrollStitch](../../../src/core/ScrollStitch.h)、[ScrollCaptureModel](../../../src/capture/ScrollCaptureModel.cpp) | 新尾的位置、上一帧拆分复原、预算、精确零分、首选并列项、模糊评分和阈值 | 生产 matcher 在宽 1–2、高 1–4、每个合法条带高及两套灰度字母表上与独立全评分比较。模型把传入帧和累计图视为独立且有效。排序比较依赖目标上的 IEEE binary64。 |
| [HistoryStack](../../../src/core/HistoryStack.h)、[AnnotationSequence](../../../src/core/Annotation.h) | 活动前缀计数；发号前检查零；MAX 后进入耗尽哨兵；observe 单调 | UI 单线程。历史的极值重放仅在临时副本将私有初值设为 MAX−1，使用原始 uint64_t 类型及 append/undo/ticket/redo 代码。 |
| [FrameQueue](../../../src/core/FrameQueue.cpp)、[MediaFrame](../../../src/core/MediaFrame.cpp) | 队列下标和计数、提交/消费/两类丢弃/待取帧守恒、重复关闭保留首个终因、预算 CAS 上界、正负 stride 每行位于分配内 | 互斥区单步及 uint64 计数取模。真实 C++ 布局检查与独立逐字节大小域比较。多线程活性、平台分配器和回收顺序另验。 |
| [EditorWindow::applyInitialPlacement](../../../src/ui/qt/EditorWindow.cpp) | 窗口在目标工作区能放下时，逐轴钳制给出离目标最近的可放置位置，已可放置的坐标原样返回 | 全体整数逻辑坐标。已经核验显示器绑定并取整，且窗口实际宽高符合输入；首帧、平台合成和其他工具的绑定有独立验收。 |
| [RecordingResult](../../../src/core/RecordingResult.h) | 首错、终结错误、可归档与取消/可恢复分类 | 穷举帧数 0/1/MAX、前错/终错、两个 finalized/stop 值；事件含四个阶段的代表错误码与成功 finish。设备和文件持久性位于模型之外。 |
| [CapturePlacement](../../../src/ui/qt/CapturePlacement.cpp) | 向内取整的合法避让区域与扩展后的选区分离 | 整数半开区间，按其中一个轴分离。屏幕身份和首绘另外验收。 |
| [VideoMp4](../../../src/recording/VideoMp4.cpp) | 取消整屏 staging 后子矩形读回索引及底向上行序有界 | 驱动提供匹配的纹理和真实行距。完整媒体由 Windows 探针解码。 |
| [Rust receive](../../../src/platform/rust/src/receive.rs)、[ReceiveArchiveSink](../../../src/services/transfer/ReceiveArchiveSink.cpp) | 限定读入容量、消耗队首前缀且保留剩余、实际写多少释放多少 | 真实 Tokio FIFO 与 Qt 流回归检查取消、EOF、承诺及持久文件。传输时延与网络调度有独立边界。 |

重新运行会输出被复制源码的 SHA256。修改公式、输入域或参考判据时同时记录变更。涉及历史票据时，也按当前绘画历史说明核对在 redo 后缀、已永久移除和所有者销毁三种状态的调用结果。[绘画历史](../../skills-hub/dev/notes/context/editor-history.md) · [上次同步的基准和摘要](../../skills-hub/dev/archive/changes/implemented/refactor_2026-12-01-project-efficiency/evidences/04-invariants.md) · [项目不变量台账](../../skills-hub/dev/archive/changes/implemented/refactor_2026-12-01-project-efficiency/invariants.md)
