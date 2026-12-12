# 04 从主实例唤起一直测到退出

[桌面实测](../evidences/04-desktop.md)　[规格](../spec.md) J1、J9、J10、C1、C3、C5、C6　[计划](../plan.md) · [测量方法](../measurements.md)

**直接依赖**　[01](01-baseline.md) 的主机清单、外部事件时基、接收器和结束判据。

**交付**　一条可重放的桌面生命周期。确认一次性和常驻入口各自的真实首帧、钉图和识别结果，以及服务全部退出所需时间。

## 范围

负责拟新增的桌面场景。按 [入口约定](../../../../../docs/qt-startup.md)、[主实例](../../../../../src/app/SingleInstance.cpp) 和 [宿主](../../../../../src/app/DesktopApplication.cpp) 的实际能力驱动，不用 IPC 确认代替截图成功。支持专用合成显示内容及唯一 QR 文本，固定每层的桌面入口与已授权限。

## 验收

- [ ] 无主实例执行 `--auto-quit`、已有主实例唤起各一次，核对正确底图、光标、拖选、缩放和负坐标屏。单独记录请求授权、决定之后及实际首帧。拒绝、忙碌、丢 ACK 或重入不得转成重复截图。物理热键与测试注入分开标记。
- [ ] 钉图可移动、缩放并关闭，状态与现有平台层级一致。真实二维码识别后独立进程收到本次文本。无结果、取消或过期窗口不得误复制。核对设置保存、语言回退、更新提示和托盘重新激活。
- [ ] 正常退出以及接收器仍持有数据时退出，检查 Linux 持有窗口的明确操作、服务排空、文件可读及主锁释放。用独立进程重新取得锁，不能靠提前释放来缩短时间。多次关闭后没有累积资源。
- [x] 对照 `startup`、`qt_single_instance`、`qt_application_one_shot`、`qt_application_primary`、`qt_qr_service`、`qt_desktop_shutdown`、`qt_application_clipboard_owner` 和 `qt_settings_autostart`。若 [M4 自启动失败](../measurements.md) 重现，保留创建、写入、关闭和读取时间线，区分产品失败与探针误判。未决前相应层不作稳定声明。
