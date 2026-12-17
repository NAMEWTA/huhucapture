# 项目长期知识

| 主题 | 何时查阅 | 入口 |
| --- | --- | --- |
| 正式发布的提交与候选 | 准备发布或在候选运行后又合并了分支 | [构建与发布](../../../../docs/building.md#版本与发行) |
| 正式候选下载中断 | Actions 候选已成功，本地读取聚合时断流 | [聚合下载故障处理](errors/qt-release-candidate-download.md) |
| 公开安装包复核 | 新版发布后验收，或按原提交复核历史版本的四个下载包 | [公开发行校验技能](../../../skills/dev-verify-public-release/SKILL.md) |
| 截图复制性能 | 需要量化直接复制、编辑后复制或长图复制的响应与资源使用 | [性能测量](../../../../docs/validation.md#性能测量) |
| 图像存储与状态证明 | 变更长图页头/尾部复用、马赛克、历史身份或录制结果 | [所有权与验证入口](context/image-storage.md) |
| 编辑器绘画历史 | 修改图形撤销、重做、批注编号、延迟回调或异步导出 | [状态、所有权与验收](context/editor-history.md) |
| 性能目标与计时范围 | 评估整轮加速上限、局部重绘和合成编码结果 | [可达性与验收](context/performance-acceptance.md) |
| Mac 平台与开发包 | 维护 Apple Silicon 构建、权限、采集与包验证 | [macOS 指南](../../../../docs/macos.md) |
| 单实例激活和退出 | 主实例处理激活后崩溃、对端未获回执或 Darwin 端点过长 | [套接字生命周期与复现](errors/qt-ipc-lifetime.md) |
| 关于页下载更新 | 应用内下载中断、续传校验失败或该版本缺少 Mac 包 | [更新服务诊断](errors/qt-update-download.md) |
| 绘画工具栏展开 | 选择工具后图片被挤压、出现双向滚动条或放大位置跳动 | [窗口与视口回归](context/editor-history.md#绘画工具栏与画布视口) |
| 录制后时长偏短 | 可变采集间隔、静音场景与 MP4 尾帧 | [时间戳与容器时长](context/performance-acceptance.md#可变帧间隔的-mp4-时长) |
