# 原生 GIF 静态库

[`src/platform/rust`](../src/platform/rust) 使用固定的 gifski 编码器和 gif 解码器。CMake 从 [构建脚本](../scripts/build-native-rust.py) 的记录验证静态库、Cargo 锁文件和实际链接输入。Windows 使用与生产 Qt 一致的动态发布 CRT。

解码在工作线程打开普通本地文件，拒绝符号链接或重解析点。它检查 GIF 尾标记和物理文件末尾、帧界限、调色板、像素和元数据预算。读取和解码支持单向取消。失败时返回的尺寸和帧数均为零；归档服务在校验完成后负责发布文件。

```sh
cargo +1.97.1 test --locked --manifest-path src/platform/rust/Cargo.toml
python scripts/build-native-rust.py
```

[原生 GIF 工作流](../.github/workflows/native-media-validation.yml) 在 Windows 和 Linux 验证真实编解码，在 Windows 另外验证桌面 GIF 录制。许可和源码来源见 [第三方通知](../third_party/NOTICE.md)。
