# 录制帧的占用与时序

Windows DXGI 的 staging 纹理按录制矩形分配，只复制这一区域。采集纹理、选区和实际映射行距分别经过检查。全输出仍使用整纹理拷贝，带光标时保持按原桌面坐标合成光标，完成后从此纹理取同一区域。无光标及 FP16 路径省去未使用的 GDI 绘制纹理。Media Foundation 使用原来的底向上行序、帧率与编码参数，复用采集结果的时机保持原有规则。[DXGI 读回](../../../../../../../../src/recording/VideoMp4.cpp) · [D3D11 子矩形复制规范](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-copysubresourceregion)

实际 Windows MP4 探针使用 DXGI。在 1920×1080 的 32 位桌面上，原生命中 252×190 的对齐区域。按有效像素字节计算，每张 staging 纹理由 8,294,400 B 降为 191,520 B，减少 97.7%。驱动的对齐开销、编码器占用和 GPU 实际分配另计。短跑 MP4 和 GIF 探针均通过，核对严格完整解码、四象限方向、时间轴、丢弃、完成后写入归档及退出恢复。示例 MP4 保存请求后 179 ms 收到完成，解出 22 帧，帧数、合成器状态和归档字节存在原始 JSON 中。该次短跑以功能为验收口径。[录制探针](../../../../../../../../tests/qt/native_recording_probe.cpp) · [有限域与算术](04-invariants.md)

```powershell
ctest --preset qt-application-windows -V -R '^(qt_native_recording_probe|native_gif_recording_probe|qt_recording_session|qt_recording_window)$'
& .agents/dev/archive/changes/implemented/refactor_2026-12-01-project-efficiency/bench/native-recording.ps1 -Baseline $baseProbe -Candidate $newProbe -Evidence $output -Size '256x192'
```

上面的成对测量使用私有目录，每 250 ms 采集进程工作集和私有提交。录像用例保存 60 秒、停止到完成时长和真实编解码报告。可设置 `-Size '1920x1080'` 并使用能容纳该尺寸的实际桌面，`-StaticPattern` 固定图案。由两个版本分别使用本项目锁定的 Rust 与 FFmpeg，串行采集，避开其他桌面负载。[测量入口](../bench/native-recording.ps1)

## 60 秒原生对照

Windows 1920×1080、100% 单屏。两张移动图案试验各一对，采样进程启动后第 4–50 秒，保持小选区、显示设置、编解码器和采样方法一致。MP4 实际使用 DXGI 30 FPS，GIF 使用 GDI 16 FPS。两边均关闭光标、系统声和麦克风。样本目录为 `temp/dev/2026-12-01-project-efficiency/sustained-mp4` 和 `sustained-gif`。

| 进程或媒体指标 | MP4 基线 → 候选 | GIF 基线 → 候选 |
| --- | ---: | ---: |
| 工作集中位数 | 152,743,936 → 142,151,680 B | 50,683,904 → 49,778,688 B |
| 取样窗口内峰值工作集 | 159,371,264 → 150,855,680 B | 52,940,800 → 51,961,856 B |
| 私有提交中位数 | 144,642,048 → 135,839,744 B | 18,944,000 → 20,127,744 B |
| 提交帧数 | 1,688 → 1,756 | 949 → 949 |
| 完整解码帧数 | 1,800 → 1,800 | 949 → 949 |
| 停止至持久回执 | 250 → 252 ms | 52 → 69 ms |

两版 MP4 完整解码验证同一 30 FPS 时间轴及实际裁剪。两版 GIF 的累计帧延迟均为 59,310 ms，全部帧经过完整解码与四象限检查。MP4 进程工作集中位数在本次对照下降约 6.9%，有待重复取样估计波动。帧提交量随实际桌面调度，停录时间和 GIF 变化只记录样本。4K、音轨同步、物理分辨率切换及 Linux PipeWire 由相应设备和会话另行验收。
