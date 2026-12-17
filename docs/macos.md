# macOS Apple Silicon

支持 macOS 15 及以上、原生 arm64。当前交付为本地开发应用和磁盘映像。Windows、Linux 正式发布准入与版本声明保持独立。请使用自己构建或能够核实来源的应用。开发包使用本地临时签名，没有 Developer ID 签名或 Apple 公证。

## 使用

在 Finder 中打开生成的磁盘映像，将完整的 `huhucapture.app` 拖到“应用程序”，退出磁盘映像后打开应用。也可以直接运行本地打包目录内的 `stage/huhucapture.app`。应用驻留菜单栏，正常启动发起截图，只启动到菜单栏可使用下方命令。

```sh
open /Applications/huhucapture.app --args --auto-start
/Applications/huhucapture.app/Contents/MacOS/huhucapture --enter=long
```

- 全局快捷键默认为 **F1**。键盘默认控制亮度时用 **Fn+F1**，或从菜单栏进入设置修改。编辑时用 ⌘Z、⇧⌘Z、⌘C、⌘S 和退格键。备注输入期间保留文本编辑行为。
- 首次截图时在“系统设置 → 隐私与安全性 → 屏幕与系统录音”中允许应用。系统要求重新打开时先退出应用。只在选择麦克风录制时申请麦克风访问。重新构建或更换签名后，系统可能再次要求授权。
- 长截图点击开始后手动滚动目标内容。按住 **Shift** 点击开始尝试自动滚动。辅助功能权限不可用时，按提示手动滚动即可。录制和长截图期间保持显示器连接及布局不变。
- 归档使用系统文稿目录中的 `huhucapture`，系统提示文稿访问时需要允许。设置使用 Qt 的用户配置目录。显式 `--portable-dir=/绝对路径` 只改变配置作用域。打开历史记录可以在 Finder 中定位文件，清理使用废纸篓。
- 在已安装的应用中设置登录启动。需要确认时，前往“系统设置 → 通用 → 登录项与扩展”。登录助手只会以 `--auto-start` 启动自身所属应用。
- CLI 继承 [启动合约](qt-startup.md)。未提供对应资产的正式版本不能作为 Mac 更新源。手动升级时退出并替换完整应用，保留个人配置和媒体目录。

## 本地构建

需要 Apple Silicon 原生终端、支持 C++20 与 macOS 15 API 的 Apple Clang、Command Line Tools 或 Xcode、Git、Python 3.11+、pkg-config、rustup。参考环境为 M5、macOS 26.6.2、Apple Clang 21、Python 3.12。macOS 15 构建机请选用 Xcode 26.3（可在终端设置 `export DEVELOPER_DIR=/Applications/Xcode_26.3.app/Contents/Developer`）。默认 Xcode 16.4 的标准库缺少项目使用的 `std::stop_token`。下面从仓库根目录和空的依赖目录开始。编解码源码恢复脚本拒绝覆盖非空工作区。已构建的同版本依赖可直接复用。

```sh
python3 -m venv .deps/env
source .deps/env/bin/activate
python -m pip install cmake==3.31.10 ninja==1.13.2 aqtinstall==3.3.0 py7zr==1.1.4
command -v pkg-config || brew install pkgconf
aqt install-qt mac desktop 6.12.1 clang_64 -O .deps/qt --archives qtbase qtsvg qttools qttranslations
rustup toolchain install 1.97.1 --profile minimal
export CMAKE_PREFIX_PATH="$PWD/.deps/qt/6.12.1/macos"
export PKG_CONFIG_PATH="$PWD/.deps/media-validation/install/lib/pkgconfig"
export MACOSX_DEPLOYMENT_TARGET=15.0
python scripts/build-native-rust.py
python scripts/build-software-media.py --jobs 4
cmake --preset qt-application-macos-release -B artifacts/cmake/macos-product -DBUILD_TESTING=OFF
cmake --build artifacts/cmake/macos-product --parallel 4
python scripts/package-macos.py --build artifacts/cmake/macos-product --qt "$CMAKE_PREFIX_PATH" --output artifacts/macos
```

打包输出必须是新目录。脚本从 CMake 安装树运行 macdeployqt，部署 Qt 插件、翻译、媒体动态库、许可、登录助手和安装标记，保留 arm64 切片，依次对嵌套组件及应用做临时签名。检查 Mach-O 依赖、构建身份和必要资源，验证 DMG 校验和，再只读挂载并启动 Cocoa 控制子进程验证无主实例时的错误路径。成功后生成 `huhucapture-v<版本>-macos-arm64.dmg` 和对应 SHA-256 文件。构建目录内的应用仍依赖开发 SDK，请使用打包输出。

## 实现边界

- [屏幕布局](../src/platform/macos/MacScreenLayout.h) 将 Quartz 点、显示器编号与分屏背板像素对应。示例 M5 在当前设置下为 1470×956 点和 2940×1912 背板像素。不要用内屏标称分辨率替代实际输出尺寸。显示器之间的空隙不接受指针定位。
- [采集](../src/platform/macos/MacCapture.mm) 使用 SCScreenshotManager 与 SCStream。按区域配置 SDR、sRGB、BGRA，保留每个屏幕最新的有效表面，读取时直接复制到受限的目标缓冲。停流后排空回调。布局变化、控件身份不符、会话失活或异常帧状态中止采集。
- [录制](../src/platform/macos/RecordingBackend.mm) 复用共享会话和时间规则。GIF 使用固定 Rust 库，MP4 首选 VideoToolbox H.264，初始化失败可在写头前回退 x264。系统声与麦克风经独立重采样后混音并编码 AAC。已选择而缺失的音轨不得伪装为静音录制成功。
- [文件提交](../src/platform/posix/FileCommitter.cpp) 在受信任同卷目录内同步文件，校验暂存身份后以 RENAME_EXCL 发布，禁止覆盖。发布后的同步失败保留目标并报告持久性未知。原始图像、媒体命名、完整校验和缩略图仍归共享服务。
- 更新只识别 `Contents/Resources/installation.json` 中的 macos/arm64/dmg。更新清单须包含对应应用主程序、QtCore 与 Cocoa 插件，下载后检查哈希及 UDIF 尾部。磁盘映像的安装由用户手动完成。

## 验证范围

沿用上方环境。首次测试需先生成真实视频样片。x265 仅用于生成测试输入，不随产品分发。

```sh
cmake --preset core
cmake --build --preset core --parallel 4
ctest --preset core --output-on-failure
cmake --preset qt-application-macos-release
cmake --build --preset qt-application-macos-release --target video_inspection_fixtures --parallel 4
bin=artifacts/cmake/application-macos-release
"$bin/video_inspection_fixtures" artifacts/video-fixtures
python scripts/build-hevc-fixtures.py --fixtures artifacts/video-fixtures --generator "$bin/video_inspection_fixtures" --cmake "$(command -v cmake)" --jobs 4
for preset in qt-application-macos-debug qt-application-macos-release; do
  cmake --preset "$preset"
  cmake --build --preset "$preset" --parallel 4
  ctest --preset "$preset" -j3
done
HUHUCAPTURE_TEST_4K=1 "$bin/qt_mp4_encoder"
```

[Mac 工作流](../.github/workflows/macos-application.yml) 对 macOS 15 和 26 分开构建。自动测试覆盖文件提交、编辑和媒体合约、受控时间线、模拟布局、无后端拒绝、独立具名剪贴板和应用生命周期。4K 测试使用持续变化的合成图案，不含屏幕读回或实时节拍。

已授权的专用桌面可以额外运行以下探针。它们会显示自绘窗口或临时注册测试热键。区域探针只校验自绘区域。快照基准在内存中连续读取完整桌面 50 次，仅打印耗时与尺寸，不保存图片。录制探针使用合成音频，均不要求麦克风。不要在锁屏、远程隐私画面或有敏感窗口遮挡时运行。

```sh
QT_QPA_PLATFORM=cocoa "$bin/screen_capture_tests" --mac-region-only
QT_QPA_PLATFORM=cocoa "$bin/screen_capture_tests" --mac-snapshot-benchmark
QT_QPA_PLATFORM=cocoa "$bin/macos_recording_probe"
QT_QPA_PLATFORM=cocoa "$bin/macos_shortcut_tests"
```

完整设备验收另需独立账户与真实设备，验证首次授权、权限拒绝与撤回、自动滚动、系统与麦克风音轨、Finder 与登录项、实体混合 DPI 多屏、热插拔、切换空间、锁屏、睡眠唤醒和长录制。屏幕仍点亮且会话不切换时的锁屏行为需要单独实测。开发包不得作为正式发布凭据。
