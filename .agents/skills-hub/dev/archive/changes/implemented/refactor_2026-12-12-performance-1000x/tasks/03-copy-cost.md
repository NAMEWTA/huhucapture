# 03 测到下一进程拿到本次截图为止

[复制实测](../evidences/03-copy-cost.md)　[规格](../spec.md) J2、J3/J5 的输出段、C2、C3、C5　[计划](../plan.md) · [测量方法](../measurements.md)

**直接依赖**　[01](01-baseline.md) 的独立接收器、关联规则、J5 图样与时基。

**交付**　J2 主场景和三条输出路径的阶段账。给出可以省掉的真实内存搬移和编码等待上限，排除剪贴板或磁盘主导的反例。

## 范围

维护 J2 和输出分段诊断。用 [截图](../../../../../../../../src/capture/CaptureSession.cpp)、单条备注的 [编辑器](../../../../../../../../src/ui/qt/EditorWindow.cpp) 和长图走同一 [媒体工作区](../../../../../../../../src/app/MediaWorkspace.cpp)。从提交追到 [归档](../../../../../../../../src/services/media/MediaArchiveService.cpp)、[系统发布](../../../../../../../../src/services/desktop/SystemClipboard.cpp) 及读完。J3/J5 重放是分析组，在完整轮中不得重复加总。

## 验收

- [ ] 对规定的 1080p 和 4K 输入用同一请求关联工作者排队、格式转换与分离、PNG 写入、完整解码、文件及目录提交、原生格式准备、发布和独立读完。逐段标明线程和重叠，区分逻辑字节和实际分配。不能用两个单测拼接一个完成时间。
- [ ] 同次 PNG 归档与接收字节相同，解码、原图位置、DPR、alpha、色彩、实际尺寸及 Windows DIBV5/DIB 或 Linux 图像格式均符合基准。重复相同输入时通过剪贴板变更和先置不同内容拒绝旧结果。
- [ ] 在专用临时存储重放名称冲突、满盘或同步失败、剪贴板占用、错 token、窗口关闭和取消。未提交、已发布但耐久未知、格式部分发布均有唯一正确回执。不得丢成品或多写一份。
- [ ] 复核 `capture_workspace_tests`、`qt_media_archive`、`qt_media_workspace`、`file_commit`、`desktop_clipboard_x11` 和 Windows 原生接收。按 [设计](../design.md) 拆出填充、深拷贝和压缩三种可省份额，证据不能区分时明确暂缓。
