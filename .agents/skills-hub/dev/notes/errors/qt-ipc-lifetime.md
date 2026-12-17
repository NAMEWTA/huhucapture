# Qt 激活回调销毁主实例时的崩溃

收到第二个实例的启动请求后，若主实例在处理激活动作时销毁了自己，观察两个进程。调用方可能报告无法确定动作是否交付，主进程可能在 `QIODevice::channelReadyRead` 或 `QAbstractSocketPrivate::canReadNotification` 中崩溃。

## 两个独立的生命周期

- [SingleInstance.cpp](../../../../../src/app/SingleInstance.cpp) 的 `readRequest` 在调用业务回调前复制函数，并用 `QPointer` 标记所有者。回调返回时先确认所有者、连接及关闭状态，失效后立即退出。该检查保护业务状态，Qt 此时仍可能在处理触发通知的套接字。
- `QLocalServer` 持有已接收的套接字。在 `readyRead` 的调用栈内销毁服务器时，即使已调用 `deleteLater()`，父对象析构仍可同步释放子对象。在 `retire` 中先停定时器、解除关联并移除连接记录，再把套接字交给同线程的应用对象，关闭连接并延迟销毁。这样 Qt 能安全返回读取通知的调用方。
- 对端没收到回执时，业务动作可能已执行。保持交付结果未知，避免自动重发导致同一次激活触发两次。

## 复现与回归

从 [跨进程测试](../../../../../scripts/test-single-instance.py) 的 `lost-ack` 分支追到 [探针](../../../../../tests/qt/single_instance_probe.cpp) 的 `--destroy-on-activation`。核对主实例只接收一次动作且正常退出，另一个进程报告结果未知。另测回调抛出、明确拒绝和进程崩溃后的接管。在 Apple Silicon 上可用以下命令复测。

```sh
ctest --preset qt-application-macos-release -R '^qt_single_instance$' --repeat until-fail:3
```

若失败发生在主实例就绪前，先看端点路径。Darwin 本地套接字路径按文件系统编码计算字节数，`/var` 规范化为 `/private/var` 后会增长。保留私有目录和完整作用域摘要，用短临时目录构造深层测试夹具。不要通过绕过端点长度检查或缩短摘要来掩盖问题。
