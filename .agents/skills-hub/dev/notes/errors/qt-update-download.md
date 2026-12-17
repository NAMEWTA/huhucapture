# 应用内下载更新

先看[关于页状态](../../../../../src/ui/qt/AboutPanel.cpp)和[更新服务](../../../../../src/services/update/UpdateService.cpp)的失败阶段。开发者获取 Actions 聚合制品时断流，另见[候选制品下载](qt-release-candidate-download.md)。

- **版本缺包**。Mac 上若正式发行清单完整、只有其他平台的包，则提示该版本无 Mac 包，允许重新检查。开发用 DMG 不代表 GitHub 已有匹配的正式包。检查[包选择](../../../../../src/services/update/ReleaseManifest.cpp)时区分损坏清单、缺包与网络错误。
- **传输中断**。重试从原 GitHub 入口获取新的跳转地址，避免复用已过期的签名链接。临时故障最多重试两次，共享该阶段的时间和重定向预算。不要自动重试证书校验失败，日志里也不要保存带签名的查询串。
- **内容不一致**。当前下载中断后，按已收字节数发出范围请求。仅在 `206` 的 `Content-Range` 与偏移、末尾和总长一致时追加。服务端以 `200` 返回完整文件时从头写入。最终仍需验证长度、包头与摘要。错误偏移不能当作成功的续传。

[qt_updates](../../../../../tests/qt/update_service_tests.cpp) 的 `recoverTransport` 和 `missingMacPackage` 覆盖以上分支。回环测试不能替代正式候选在各目标平台的真实安装包和关于页验证。
