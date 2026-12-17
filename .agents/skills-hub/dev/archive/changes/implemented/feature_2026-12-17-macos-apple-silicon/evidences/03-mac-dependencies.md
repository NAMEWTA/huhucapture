# 03 固定 Qt、Rust 和媒体依赖

[任务](../tasks/03-mac-dependencies.md) · [环境与记录位置](../progress.md)

Qt 6.12.1、Rust 1.97.1 aarch64-apple-darwin、x264 164、FFmpeg 9.0.2 构建成功。硬件编码器和 MP3 解码组件已检查。另生成 15 个原始视频检验样片和 10 个 HEVC 样片。

复验使用指南中的环境及 Release 输出目录变量 `bin`。

```sh
python scripts/build-native-rust.py && python scripts/build-software-media.py --jobs 4
```

日志　rust-final.log、media.log、hevc.log
