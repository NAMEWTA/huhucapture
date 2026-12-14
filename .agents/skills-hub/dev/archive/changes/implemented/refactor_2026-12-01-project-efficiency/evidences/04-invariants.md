# 形式验证结果

Z3 4.15.4 的 31 项符号义务均完成。每项前提 SAT，加入结论的否定后 UNSAT。基线覆盖布局、块均值、上一帧复原、接纳预算、计分精度、队列终因与 64 位身份。集成复验增加五项。选区避让的整数候选与扩展边缘无交集，DXGI 源子矩形及反向行号有界，映射行及输出跨度有界，Rust 合并读取保留待取后缀且不超容量，实际接收写入每个字节只释放等量的预留。[项目验证技能](../../../../../../../skills/dev-formal-verify-image-storage/SKILL.md) · [全项目台账](../invariants.md)

| 生产 C++ 受检对象 | 完整域或轨迹 | 隔离故障及首次反例 |
| --- | --- | --- |
| mosaicPixels | 396,384 个组合。非对齐输入，RGBA 四通道独立二值、宽高各 1–2、padding 0/1、块长 1–3 | 少复制一个行尾字节，在宽 1、高 2、padding 0、块长 2、mask 8 时与独立均值不符。 |
| 两个滚动 matcher | 186,744 组（每组检查两函数）。宽 1–2、高 1–4、全部合法 strip 高；每字节属于 {0,200} 或 {0,255}，独立完整评分含并列与底部阈值 | 精确匹配强制返回 0 于 high=200、宽 1、高 2、strip 1、前帧掩码 1、当前 0 时偏离原公式。 |
| ScrollCaptureModel | 真实业务状态测试。最近接受的页头、alpha、静止、自动九次、手动、有预算、连续移动、失败和交回像素 | 用结果的最初页头代替最近接受页头，重复上一帧会错误地进入等待稳定。 |
| HistoryStack | 只将私有副本的真实 uint64_t 初值移至 MAX−1，append 两项、undo、尝试再次 append、查询票据和 redo | 取消耗尽守卫会动到 redo 并发出零号。工作树改为在动 redo 前拒绝耗尽；EditorDocument 和 Qt 调用者传播失败。 |
| RecordingResult | 2,916 个状态/动作/停止组合。空及非空帧、首次错误、终结错误、finalized、各阶段事件和两种 stop 值 | 去掉首错守卫后，1 帧且此前失败的结果错误地可以归档。 |
| Core::validFramePlane | 980,100 种布局，用逐字节标记检测实际行的越界和互相覆盖。行数与活动字节各 0–4、stride −5…5、平面偏移 0–3、首行/平面长度 0–8、分配 0–10 B。另测真实 PTRDIFF_MIN | 负步长把合法相等边界误写为严格小于。首例为一行一字节，stride −5，首行从 0 开始，分配 1 B。 |

六个受控差错都是对实际生产源副本的修改，各自依次获得退出码 0、1、0。编号边界用真实 64 位计数器。每次编译都独立，模型未处理 C++ 标准库、分配器、线程调度、驱动和文件系统的实现。编解码、UI、跨平台并发和清理路径中剩余的证明义务已逐项登记。

```powershell
python -m pip install z3-solver==4.15.4.0
python .agents/skills/dev-formal-verify-image-storage/check.py
```

本机运行使用隔离 Python 和 GCC 16.1.0，退出 0。基准提交 `b66f3a4` 加工作树改动。运行副本的源码 SHA256（Windows 工作树文件字节）：

| 文件 | SHA256 |
| --- | --- |
| core/HistoryStack.h | `8faf81d63c77f73d46d3b9610dcce1092b14af2e0946f2723f2a994b99ddfcb9` |
| core/MosaicPixels.h | `4aca5e35699e3a3715e03bdce7ae5fb04ac8a57e268e97ce362cac26070583e2` |
| core/PixelBuffer.h | `e99c10fb8b4b96f10968da51aa7ddceb2900b3fe4cae933328df3df1c939ddfc` |
| core/ScrollStitch.h | `7739c7a831beade23d8c990c48a08d735c983bd8303397f6ec839c5fde397d59` |
| core/RecordingResult.h | `b9fdd2b6ae06b28c540eca31c91077c4bc594b1d34bb51b711363b2f4533ad1b` |
| capture/ScrollCaptureModel.h | `884611f6ece6032148198136d5109c3280d8b1aafd209a8d2b8b3ddc94b650bd` |
| capture/ScrollCaptureModel.cpp | `1d350ccab45de2448833d3c35e60aa39fd191210ba9dd03ad66e68150b97f4f3` |

帧与队列相关的实现摘要为 `core/MediaFrame.cpp` 的 `b28621c249d716daede9fd91abdf4b8f502e2a6a809363f6b6c7e5d436f405cb` 和 `core/FrameQueue.cpp` 的 `b6f672665b99157abc647aff09952354fe9c0036ce1fb853fcf3c178781fdfce`。复跑列出定位、DXGI 和接收的映射源码 SHA256。完整命令输出位于仓库根 `temp/dev/2026-12-01-project-efficiency/formal-final.log`。新增算术与窗口首次绘制、解码时间轴及 TLS 字节回归共同验收，后者分别记录在 [06](06-selection-placement.md)、[07](07-recording-frames.md) 和 [09](09-transfer-completion.md)。
