# 13 集成验证记录

[验收清单](../tasks/13-integrated.md) · [规格](../spec.md) · [复测环境](../measurements.md#复现入口) · [进度](../progress.md)

`R` 为仓库内 `temp/dev/2026-12-12-performance-1000x` 的绝对路径。未标明的运行原件相对于该目录。初测使用 `2f0b7d2b` 的原生采集代码、Linux 生产预设 RelWithDebInfo、Qt 6.12.1。系统为 Ubuntu 26.04，内核 `7.0.0-48-generic`，amd64。各阶段独立记录，禁止把基准或诊断样本算入组合验收。

## 受控 Wayland 桌面

没有访问用户桌面或共享剪贴板。会话、配置、测试文件、D-Bus、compositor 和录屏源各自隔离。测试软件包通过 APT 清单核对后只在工作区展开，宿主包数据库未改动。

- `scripts/test-wayland-parent.py "$R/app/portal_parent_probe" --artifacts "$R/wayland/production-parent"` 用独立只读根目录叠加 Sway 软件包。导出、取消、超时、失效、销毁及所有者销毁的 6 种模式都通过并排空。真实 XDG toplevel 协议，非物理桌面。
- 文档门户无法在最初的嵌套隔离层挂载私有 FUSE 目录。改在单独的无头会话执行 `python3 -B "$R/verification/host-probes/scripts/test-wayland-clipboard.py" "$R/app/desktop_clipboard_tests" --artifacts "$R/wayland/clipboard-host"`。脚本内容与仓库相同，辅助程序仅改 Sway、swaymsg、wtype 的查找路径，差异 `verification/host-probes/control-paths.diff`。实际软件包清单在 `DPKG_ADMINDIR="$R/verification/tools-root/var/lib/dpkg"`。Sway 1.11、wtype 0.4，真实键盘序列、独立进程 PNG/URI/Unicode、取消、文件替换、无 Documents 门户时保留旧剪贴板及退还租约通过，`cleanup.json` 无错误。这是本机补充验证。
- `scripts/build-validation-desktop.py` 在仅覆盖构建头文件和工具的私有环境中构建依赖锁指定的 Sway 与 Portal-wlr。第一次缺 mtdev 开发文件。补齐后 GCC 15 / C23 下 wlroots 的 `xcursor/xcursor.c` 丢弃 `const`，该编译单元额外加 `-Wno-error=discarded-qualifiers`，原警告保留。所有上游源码、锁及仓库脚本不变。`verification/desktop-build/build3.log` 和 `desktop-third/build-info.json` 给出真实构建与运行库摘要。这项编译条件差异不代表在 CI 上通过。

### 真实首帧失败

1. 首次运行平台探针时宿主没有安装 wlr 门户描述，`wayland/app-pipewire_capture_probe.log` 报 ScreenCast interface 不存在。用锁定后端自己的 `share/xdg-desktop-portal/portals` 配置 `XDG_DESKTOP_PORTAL_DIR`，保留授权、原生帧和包校验。
2. 系统 PipeWire 1.6.2、WirePlumber 0.5.13、xdg-desktop-portal 1.21.1、固定客户端 1.6.11 和固定后端。`wayland/app2-pipewire_capture_probe.log` 已收到 `authorized`，首帧前进程退出 -11。清理时另遇私有 gvfs 断开，后续设置 `GIO_USE_VFS=local`。同一桌面在 GDB 下再次崩溃，`diagnostic/pipewire-capture-gdb.log` 显示 `Capture::processFrames → copyFrame → memcpy`。从头至此原生视频采集生产文件与基准逐字一致。失败会话排除在任何提速计算外，保留失败原因。

## 算术与负例的边界

`dev-formal-verify-image-storage` 的总入口首次因缺少 Z3 失败，原件 `formal-check.log`。另把 `z3-solver==4.15.4.0` 安装在隔离目录，执行以下命令得到 `arithmetic.log` 中 31 项 UNSAT。该套件还引用本次上游已移除的 `platform/rust/src/receive.rs` 和 `services/transfer/ReceiveArchiveSink.cpp`。最后两条接收相关模型不映射当前产品，不能宣布完整形式化验证通过。

```bash
PYTHONPATH="$R/verification/z3" python3 -B .agents/skills/dev-formal-verify-image-storage/arithmetic.py
```

`formal-subset.log` 单列仍能对应当前代码的六组 C++ 检查。使用原检查脚本中的文件列表、编译方法和六个变异，在临时源副本上分别得到原版 0、故意破坏 1、恢复后 0。帧平面穷举 980100 项、马赛克 396384 项、匹配 186744 项。局部算术与边界检查无法证明实际外部映射有读权限，原生首帧必须独立验证。

## 故障判定与修复

在独立会话启动同一探针，用 `PIPEWIRE_DEBUG=4` 和 GDB 抓获出错线程，执行 `frame 2`、`p data`、`p *data.chunk`、`info proc mappings`。`diagnostic/pipewire-capture-gdb2.log` 和 `wayland/gdb2-pipewire_capture_probe/capture/probe.stderr.log` 共同确认首帧 type 2、flags 8，平面与 chunk 均为 1,920,000 B、步幅 3200，偏移 0。复制源正好位于 1,921,024 B 的 `---s` 映射开头。固定的 [stream.c 源码依据](../../../../../docs/linux-pipewire.md) 说明 `MAPPABLE` 只决定是否映射，未给读写位时 `prot=0`。空指针检查不足以判断是否能读。

在 [原生测试](../../../../../tests/platform/pipewire_memfd_tests.cpp) 新增真实 `PROT_NONE`、`PROT_READ` 与写权限对照。原版 `13-pipe-red.log` 因不能从不可读映射回退而失败。修改 [采集](../../../../../src/platform/linux/pipewire/PipeWireCapture.cpp) 和 [既有映射管理](../../../../../src/platform/linux/pipewire/PipeWireMemFdMappings.cpp)，非空且明确可读的内存继续直接借用，缺访问标志者复用同一授权池内核验过的只读映射，明确只写的 plane 返回失败。没有新建第二套 mapper、修改生产者数据、变更缓冲数、放宽范围或跨回调持有像素。

```bash
rig="$R/verification/desktop-build/desktop-third"
export DPKG_ADMINDIR="$R/verification/tools-root/var/lib/dpkg"
export XDG_DESKTOP_PORTAL_DIR="$rig/install/share/xdg-desktop-portal/portals" GIO_USE_VFS=local
cmake --build "$R/app" --parallel 2 --target pipewire_memfd_tests pipewire_fd_tests \
  pipewire_capture_probe live_capture_source_probe live_capture_refresh_probe
ctest --test-dir "$R/app" -C RelWithDebInfo --output-on-failure \
  -R '^pipewire_(memfd_tests|fd_tests|audio)$'
for probe in pipewire_capture_probe live_capture_source_probe live_capture_refresh_probe; do
  extra=()
  if [ "$probe" = live_capture_refresh_probe ]; then extra=(--modes capture); fi
  python3 -B scripts/test-pipewire-capture.py "$R/app/$probe" \
    --pipewire-prefix .deps/pipewire-validation/install \
    --portal-backend "$rig/install/libexec/xdg-desktop-portal-wlr" \
    --backend-build-info "$rig/build-info.json" --artifacts "$R/wayland/fixed1-$probe" "${extra[@]}"
done
```

`13-pipe-green.log` 3/3。`wayland/fixed1-*` 下采集、尺寸变更、守护进程中断三种模式分别取得、匹配并归还 16、18、6 帧，均无池或损坏丢弃。共享源三种模式通过，遮挡后首帧错误像素为 0。物理桌面、硬件 DMA-BUF、真实用户授权和硬件音频仍需单独验收。

### 分数缩放

在 125%、150% 的输出中，旧断言从已圆整的边缘减去独立圆整的偏移，可能落到相邻的浅色带。测试改为将逻辑画布向外各扩一、二个逻辑像素，对每个矩形的左上和右下半开端点分别映射到设备坐标。继续比较四侧明暗差大于 128、角像素和无边框导出。产品边框没有变更。`13-frame-dpr-*.log` 已越过边框断言，发现后续的手柄恢复问题。修复后 [08](08-hover.md) 在 1、1.25、1.5、2 下整套组件检查通过。

## 连续使用与销毁

用生产构建 `region3` 的相同对象和编译选项建立两份只改测试端的诊断程序。两者都跑在独立 3840×2160 Xvfb，所有图片均为合成样本。可执行文件、源码与脚本均存放在 `$R/diagnostic`。`cycles.cpp` 保留同一 `DesktopApplication`，通过真实热键、原生截图和选区完成操作。每次取证前排干已投递事件并要求媒体、录制与剪贴板服务空闲。`lifecycle.cpp` 保留同一 `QApplication` 但拆除并新建业务主实例及其临时存储。录制使用 640×360 无声 3 秒短片、直接停止并复制。每次独立进程核对新路径，每份录屏完成后全量解码。驻留模式还在退出后重新哈希全部 20 份归档。测试端批次不能代替 60 秒整套计时。

```bash
D="$R/diagnostic"
for variant in cycles lifecycle; do
  first=desktop
  if [ "$variant" = lifecycle ]; then first=startup; fi
  for job in "$first" record-region-short; do
    dest="$D/13-repeat-$variant-$job"
    mkdir "$dest"
    xvfb-run -a -s "-screen 0 3840x2160x24 -nolisten tcp" env QT_QPA_PLATFORM=xcb \
      timeout -k 8s 290s "$D/$variant" --isolated "$job" >"$dest/data.jsonl" 2>"$dest/events.log"
  done
done
python3 -B "$D/report-lifecycle.py" "$D" 13-repeat
```

`13-r1-*` 原件和 `13-r1.txt` 汇总。`cycles` 的散列为 `4a96c5a67d2abce6f0c6076417f983bb3f638377745caddade64b39520687b72`，`lifecycle` 为 `4f5712947b20a8f1114751cf86698b1076c01c39cbd6f6436b4d548b1a1abba4`。下面是每次完成后的范围，RSS 为该批进程最高水位。

| 场景 | 成功 | fd | 线程 | 顶层控件 | 最高 RSS KiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| 驻留 F1、框选、取消 | 50/50 | 17 | 8 | 3 | 149264 |
| 驻留录屏停止 | 20/20 | 20 | 11–12 | 5 | 364132 |
| 重建一次性截图 | 50/50 | 13 | 7 | 0 | 190080 |
| 重建录制实例 | 20/20 | 14 | 8 | 0 | 431032 |

驻留两组都只有一次退出回执，退出后 fd 与线程分别降到 13 / 7 和 14 / 8。残留的一个顶层控件是显示测试图案的窗口。全局 Qt 线程和图形驱动仍在，整个诊断进程随后以 0 退出。取消的截图未归档。已完成的 20 份录像没有重复路径或退出后的哈希变化。重建业务实例的录像分别解码 87–92 帧。此项未直接计数每一把读租约和每个队列的瞬时高水位。

### 内存上涨追查

1. `13-r1-lifecycle-startup` 的匿名内存由 6176 到 86032 KiB，奇偶轮变化很大，fd、线程、窗口计数稳定。只在诊断版 `trim.cpp` 调用 `mallinfo2` 和 `malloc_trim(0)`，第 1 到 50 轮堆占用从 1957824 到 12568176 B，存在约 10.6 MB 的增长，不能单用分配器不归还页解释。
2. 用 `libjemalloc.so.2` 诊断同一场景，在第 1、5、10、20、40、50 次后取样 `prof.dump`。`13-heap/retained.log` 及 `parse-retained.py` 指向测试端 `desktop.cpp` 的 `expose → QPixmap::fromImage → QImage::detach`，第 5 与第 50 次间此栈增加 43 个分配、9863168 B。每个测试图案 300×180，Qt 全局 pixmap 缓存预算 10240 KiB。
3. 另建 `cache.cpp`，只在测试进程每轮后清空 `QPixmapCache`，其余与 trim 相同。`13-diag-cache-startup` 的堆占用由 1951328 到 2012640 B。后 10 次仅增 2496 B。无清理的驻留测试使用同一图案，截屏组最高水位在第二次后稳定。没有改动生产缓存策略。这组检查解释主要增量，不足以证明所有工具包状态都已释放。
4. 未屏蔽系统库的 LeakSanitizer 检查有报告。`13-lsan-baseline` 的原版 `original2` 启动 1 次、`13-lsan` 的 `lifecycle` 启动 50 次，分别由 `LD_PRELOAD="$(g++ -print-file-name=liblsan.so)"` 启动。两者都以设定的 52 退出，均报告 17 项合计 1898 B，分配栈涉及 libdbus 与 fontconfig。没有标记泄漏检查通过。

## 真实 PipeWire 音频图

被测 `app/pipewire_audio_graph_probe` 的 SHA-256 为 `e122b47e2398f6e928fe06bb6c75e2b51e5f4ec00a7ecd29a0a0a01844a8289d`，在产品改动前构建。此 Change 未修改音频实现。使用锁定版本真实守护进程和隔离的可控 PCM 信号，未访问用户音源。仅在新的隔离目录复测。

```bash
python3 -B scripts/test-pipewire-audio.py "$R/app/pipewire_audio_graph_probe" \
  "$R/app/pipewire_audio_signal" --pipewire-prefix .deps/pipewire-validation/install \
  --pipewire-build-info .deps/pipewire-validation/build-info.json --artifacts "$R/audio-repeat"
```

- `13-audio` 首轮 3/6，削波混音、守护进程终止及音源中断通过。系统声、麦克风、两路混音皆出现约 5.3 ms 空洞。`13-retry-audio` 复测 0/6，`13-affinity-audio` 使用 `taskset --cpu-list 0,4,6,7` 约束测试进程后为 2/6。后两轮同样保留每个目录下的 `capture.log` 和 `summary.json`。记录时主机负载较高，但不能仅凭负载判定原因。
- 只在隔离副本记录音频回调时钟，使用相同脚本重放混音、系统声、麦克风。`13-cycle-audio/*/capture.log` 三次失败处都观察到 48 kHz 下原生时钟增加 10,666,667 ns，ticks 增加 512，而交付的一包只有 256 帧，延迟仍为 256。混音两路同时出现。记录到的 `gap_ns` 分别为 5,318,819、5,315,627、5,320,315，错误为 `EPIPE`。音频原始输入存在缺口，生产端按契约报错。没有放宽连续性、插补样本或将重试单项拼成一次通过。物理采集设备和长时间音画同步另验。

- 未并行构建的 `13-no-build-audio` 与 `13-quiet2-audio` 各通过 5/6，失败项分别为系统声、混音。限制 `taskset --cpu-list 3,4,5,7` 的 `13-quiet-scope-audio` 通过 3/6，麦克风、混音、削波混音失败。随后 `13-idle3-audio` 不设 CPU 亲和性，未并行其他测试或构建，相同二进制一次完整 6/6 通过，`summary.json` 记录无失败。前四项各 144000 帧，后两项分别在故障注入后报告原生错误 32 并释放描述符。既有间歇性失败仍保留，非本次改动带来的性能收益。

## 集成版复核

### 构建与契约

依[基准命令](../measurements.md#复现入口)设定本机锁定依赖和隔离环境，验证用源与产品分开构建。生产程序 `app/huhucapture` 的 SHA-256 为 `7e7fa748a8faf5fa5a4b2eea50a8b1df705f2e04f44a127b2ff12163983694c6`。

```bash
cmake --preset core -B "$R/core"
cmake --build "$R/core" --parallel 2
ctest --test-dir "$R/core" --no-tests=error --output-on-failure
cargo test --locked -p huhucapture-native --no-fail-fast --target-dir "$R/cargo"
export PIPEWIRE_MODULE_DIR="$PWD/.deps/pipewire-validation/install/lib/pipewire-0.3"
export SPA_PLUGIN_DIR="$PWD/.deps/pipewire-validation/install/lib/spa-0.2"
export PIPEWIRE_CONFIG_DIR="$PWD/.deps/pipewire-validation/install/share/pipewire"
for kind in Debug Release; do
  dir="$R/qt-$kind"
  cmake --preset qt-validation -B "$dir" -DCMAKE_BUILD_TYPE="$kind" \
    -DHUHUCAPTURE_PORTAL_VALIDATION=ON -DHUHUCAPTURE_FFMPEG_VALIDATION=ON \
    -DHUHUCAPTURE_PIPEWIRE_VALIDATION=ON -DHUHUCAPTURE_DESKTOP_VALIDATION=ON
  cmake --build "$dir" --config "$kind" --parallel 2
  ctest --test-dir "$dir" -C "$kind" --output-on-failure --no-tests=error -j1
done
cmake --build "$R/app" --parallel 2
cmake --build "$R/app" --parallel 2 --target desktop_performance
ctest --test-dir "$R/app" -C RelWithDebInfo --no-tests=error --output-on-failure -j1
```

| 记录 | 通过 | 说明 |
| --- | ---: | --- |
| `13-core-test.log` | 44/44 | 24.43 s，独立纯核心预设 |
| `13-rust-tests.log` | 7/7 | 首次私有 HOME 缺 Cargo 缓存，见 `13-rust-empty-cache.log`。先指定预置缓存，离线、锁定试验 |
| `13r3-qt-Debug-tests.log` | 99/99 | 40.31 s |
| `13r3-qt-Release-tests.log` | 99/99 | 36.50 s |
| `13-final-app-tests.log` | 124/124 | 60.01 s，生产预设与完整视频夹具，含协议 3 汇总器 |

不同预设有重叠，不累计测试数。未跑 Windows、发行包、物理设备、真实用户确认或发布操作。

### 读映射的二次验证

审查补充两个原生反例。`13-borrow-red-tests.log` 复现显式可读指针绕过文件截短检查，`13-wide-red-tests.log` 复现对齐后绝对端点超出 32 位。修正后先核验 FD 类型、权限、所属池、撤销通知能力和实际文件长度，再决定是否直借。新建兼容映射另以宽整数核验对齐后的绝对端点。仍需生产者在合法借用期间遵守缓冲区契约。`13-borrow-green-tests.log` 3/3 通过。按上文 `fixed1` 命令以不同输出目录重测。

- `wayland/bounds2-*` 用生产预设复跑 7 个场景。3 个直接模式分别借还 16、18、6 帧。共享源与刷新也通过。
- `wayland/r7debug-*` 和 `wayland/r7release-*` 各自的采集 3 项、共享源 3 项、遮挡恢复 1 项都过。相同两种配置还通过窗口挂接、取消、失效、销毁和独立剪贴板检查。

### 受控 Wayland 手动长图

测试源与二进制为 `diagnostic/way-scroll.cpp`、`diagnostic/way-scroll`。由 `diagnostic/build-variant.py desktop_performance tests/qt/performance/probe.cpp way-scroll` 链接生产静态库，只有测试入口不同。分别设 `HH_MANUAL_CHOICE=save` 和 `copy`，沿用上文的 Portal 环境，独立 Sway 与 D-Bus，按 `scripts/test-pipewire-capture.py "$R/diagnostic/way-scroll" --modes capture` 和上文的固定前缀、backend 及构建清单运行。每次指定新的 `--artifacts`。

在私有 1920×1080 桌面显示[行列编码页](../../../../../tests/qt/scroll_page.h)。授权前传入的初始图为品红色。`ScrollController` 再次通过 Portal 请求真实流，测试端在授权图上发送框选，检查开始时控制窗已隐藏且无曝光，再核对 `refreshed` 送达的第一帧选区。用实际虚拟键盘向测试页面发送 Page Down，每次更新 24 行，等待生产进度逐步确认。通过页面绑定的 F12 触发外部完成。未经过桌面全局快捷键配置或物理用户点击。

- `wayland/wayman1-way-scroll` 首次诊断误以为放开选区后仍在调整。入口设置的动作已由 `CaptureSession::pointerRelease` 自动发起，故撤掉测试端的重复请求。产品未改。
- `wayman2/4/6` 各追加两次，220×180 得到 220×228，另存与归档字节相同，三次归档 SHA-256 均为 `5ae2222ebda4abe12a09e18e8ababd3a4aa169c3368ff55fa08817fd721db158`。
- `wayman3/5/7` 有 16 行固定页头，各追加六次，1280×720 得到 1280×864。独立 `desktop_clipboard_tests --read-shared-png` 验证原生剪贴板与归档完全一致，三次摘要均为 `524668d2fcb641267868cabce887feac54adbd993bbfbc75eff0e0d45dc18385`。
- 以上六次刷新各一次，无控制窗污染。全部成品逐像素匹配，无多余归档，关闭后排空。文件位于 `wayland/waymanN-way-scroll/capture/{result.json,probe.stderr.log,captured-frame.png}`。原版在本机真实首帧即崩溃，不能将这些成功样本折算速度比。

### 手动长图中断与重试

在组合计时前，沿用上述私有桌面和同一组生产库，只改诊断用入口 `diagnostic/way-fault.cpp`。`wayland/wayfault1-way-fault` 保留三个独立会话的 `result.json`、`probe.stderr.log` 和原生帧。通过 `scripts/test-pipewire-capture.py` 运行此诊断，使用三种默认模式。将 `streamReady` 在故障组延后到已追加两次，用现有脚本改私有输出分辨率或结束其自有守护进程。

| 模式 | 预期和实际结果 |
| --- | --- |
| capture | 静止 1400 ms 不追加。两次追加后 F12 完成 |
| resize | 同样静止和追加后收到格式协商已改变的明确错误。保留上次完整图 |
| daemon-loss | 在同一时点中止受控守护进程，收到 `connection error`。保留上次完整图 |

三种模式都能取消一次实际另存弹窗，检查没有新增归档、尺寸仍是 220×228，重试后得到唯一归档。另存与归档字节一致，全部匹配行列图案，与无故障对照同为 `5ae2222e…db158`。未声称所有授权撤销、停止与关闭相互交错的组合均已穷举。

### 组合版连续使用

按上文 `cycles` 与 `lifecycle` 方法重建，旧诊断存于 `diagnostic/r1-original`。`diagnostic/13-r2-*` 以 `python3 -B "$R/diagnostic/report-lifecycle.py" "$R/diagnostic" 13-r2` 重核。进程退出码均为 0。诊断间并行，未取速度数据。

| 场景 | 成功 | 每轮 fd / 线程 / 顶层控件 | 首次 → 最后 RSS KiB | 峰值 KiB |
| --- | ---: | --- | ---: | ---: |
| 同一主实例截图取消 | 50/50 | 17 / 8 / 3 | 51784 → 116820 | 148692 |
| 同一主实例录屏停止 | 20/20 | 20 / 11 / 5 | 258492 → 265948 | 362648 |
| 重建一次性截图实例 | 50/50 | 13 / 7 / 0 | 46676 → 126568 | 190828 |
| 重建录制实例 | 20/20 | 14 / 8 / 0 | 129284 → 361420 | 491112 |

驻留两组各收到唯一退出回执，停止后 fd / 线程降至 13 / 7 和 14 / 8。截图未归档，20 份完成的录屏在退出后仍可读。重建模式的 20 次录制均解码 92 帧。内存有增长，前述夹具缓存与分配器诊断只解释了部分来源，不能据此标记无内存退化。未直接采集每个队列或租约的瞬时峰值。

另用相同测试源码分别链接 `app-base` 中的原版组件，运行 `cycles-A` 与 `lifecycle-A`。原件 `diagnostic/13-r2A-*`，汇总 `13-r2A.txt`。原版同样通过 50、20、50、20 次，四组的 fd 与线程数逐组等于上表。RSS 按相同顺序，首次 → 最后 / 最高水位单位均为 KiB。

| 原版场景 | 首次 → 最后 | 最高水位 |
| --- | ---: | ---: |
| 同一实例截图 | 51628 → 116664 | 180716 |
| 同一实例录屏 | 258348 → 266612 | 363444 |
| 重建截图实例 | 46548 → 126432 | 190740 |
| 重建录制实例 | 129404 → 266464 | 459732 |

前三组末轮 RSS 与候选版接近。重建录制实例的候选末轮高 94956 KiB，峰值高 31380 KiB。两端这组每段均解码 92 帧，退出时窗口计数都为零。此处每版只跑了一批，负载不同，不能据此归因或排除内存退化。

### 同目录回退演练

`diagnostic/rollback{A,B}.cpp` 源码完全相同，SHA-256 为 `97de1e22520b414421ec00f637b082d7b03affa5bc064b6eff8e1cc1e90cf898`。分别链接经过源码核对的 `app-base` 和 `app`。运行 `diagnostic/rollback-1` 这个新建目录，前后由外部逐文件 SHA-256 校验。`rb-1-{init,candidate,restored,confirm}.log` 记录四次独立执行。历史条目数为 1 → 2 → 3 → 3。

1. 原版建立语言、画笔宽度、自有归档、另存、无关文件和截断一半的 MP4。每次重新进入两版都验证截断媒体被拒绝，先经历 1/8、7.9、1 三个缩放值，再真实打开并取消另存，保留原编辑图和归档数。
2. 原版和组合版均成功重试，分别存入带透明度的不同 211×145 图像。选定的另存副本与对应归档字节相同，解码与预期一致。组合版将完整 CI MP4 写入服务分配的暂存文件，关闭写句柄，在提交前请求取消，检查原件所有权并保留恢复路径。
3. 每次关闭编辑器并排空媒体、剪贴板与文件展示服务，再切回原版。由原版从保留路径重新导入，完整解码后耐久提交。原暂存文件和正式录屏摘要均为 `60b814a937bf596df81a7364226ee2f9a69723c778e3a34f45071ca823c3f567`。原暂存名没有列入历史。
4. 再次进入组合版，读取三项并检查不存在残留读租约。各步检查此前每个文件的内容。`rb-1-final.sha` 与末轮运行前清单完全相同，配置摘要始终为 `6c0a3ad1ad212003df64a9f48865889c7738a4fc886406c4272115fc73fce7ce`。不涉及切换用户安装包、用户配置或用户媒体。

## X11 组合对照的预注册

2026-12-12 08:26 UTC，在下列整套 A/A、A/B 开始前冻结。前述单次试跑、候选筛选、诊断取图及外部视频取证均不并入。主流程包含 15 个独立进程，顺序固定。每个进程使用自己的临时内容和新应用实例，系统页缓存自然。`startup` 和 `desktop` 分开一次性与驻留路径。此处仅对应 `fresh-process` 层。`editor-small` 与短片是补充用例，不加入已锁定的主流程。

| 对象 | SHA-256 |
| --- | --- |
| `basev3`，原版 A | `bc9d1d1c08e05b55cd29331f550093404b0196c179b34afcfe6c29d45111a6c2` |
| `region7`，组合版 B | `b6003f79354b9033e1f2dfabd33abd61a1ca05feedbcd2cf1ce99dab6a4c533e` |
| `driver-v3.sha256`，源清单 | `11085dfd8d1a8f250bdb731eadcfbd05e436eb1a661d1a0ac3dab9263778ddf1` |
| `compare.py`，协议 3 | `22462c3eaf1d13cb6e3a529610d24985257515832424a06d46a7c06d7f2bfbfd` |
| 本机批量复测命令 `13-pair.sh` | `8294c80c8ddf919dbfe4d5c4e17b9e457276e53bdcfb1f4cc99b5a7e43fcc00c` |

原版从 `git archive 2f0b7d2b` 独立生成 `benchmark-base`。对 `src/` 全部 272 个文件计算 Git blob ID，逐项与基准树匹配。另复制测试端、共享滚动页面及测试注册，使用相同预设、锁、依赖和参数编译 `app-base/desktop_performance`。B 与工作树生产构建的同名程序逐字节一致。`measures/13-protocol3.jsonl` 预检的 16 个场景含回环、10 图形和三段短录制，两端均通过。

- A/A 五批，批号 1–5，种子 `2026121200 + 批号`。A/B 五十批，批号 1–50，种子 `2026121300 + 批号`。每批独立 Xvfb，每批两对，AB 和 BA 各一次。批次顺序固定，逐个执行。不据中途结果筛选输入、修改版本或改变次序。最后五批单列复验，亦保留在全量中。
- 每场景超时 300 秒。任何错误、异常退出、超时或输出不符均原样保留，停止该批并排查。若能恢复，在另一文件以相同输入和种子重跑整批。所有失败另计。无有效结果的批、时限不足及未测平台明确列缺口。不截取半轮，不删慢值。
- 报告等待 `W` 与进程时长，先逐轮求和，再取中位数比，p95 取升序项 `ceil(0.95 n)`。A/A 的 `p95(|B/A−1|)` 给出噪声参考。用种子 `2026121401` 按批连同两对整体有放回重采样 10000 次，等待报告 A/B 中间 95% 区间与第 5 百分位。尾部与资源报告 B/A 的第 95 百分位，额外检查相邻批相关性。单宿主同日相关时只列条件估计。缺少的层不计算 G 或宣称正式通过。

```bash
# 环境按上文，R 指隔离目录，F 指 CI 视频夹具目录
export HUHUCAPTURE_PERF_MP4="$F/valid.mp4"
cases=(startup copy-1080 copy-4k notes-1 notes-10 notes-50 editor-sparse editor-overlap
       scroll-save scroll-copy record-gif record-mp4 record-region history desktop)
for series in aa full; do
  offset=2026121200
  last=5
  other=()
  if [ "$series" = full ]; then
    offset=2026121300
    last=50
    other=(--b "$R/region7")
  fi
  for ((i=1;i<=last;++i)); do
    name=$(printf '13-%s-%02d' "$series" "$i")
    xvfb-run -a -s "-screen 0 3840x2160x24 -nolisten tcp" env QT_QPA_PLATFORM=xcb \
      python3 -B tests/qt/performance/compare.py "$R/measures/$name.jsonl" --isolated \
      --a "$R/basev3" "${other[@]}" --pairs 2 --seed "$((offset+i))" --timeout 300 --cases "${cases[@]}"
  done
done
```

冻结时复查一次全部 272 项原始生产源和相同的测试源。与原始生产树不同的只有编辑器 4 项与 Linux PipeWire 3 项。`13-pair-frozen.sha256` 的文件摘要为 `09b3cad971be2daffa92d7d8cab389a52acc357416bcd6f47249472b35264e1f`，每个批次前后都复查两份可执行文件、固定媒体、计时驱动、生产差异源和本机运行命令的摘要。

## X11 同版校准

`measures/13-aa-01.jsonl` 至 `13-aa-05.jsonl`，各有同名校验表。五个文件按「文件名、空格、SHA-256、换行」拼接再做 SHA-256 结果 `e639d00a949cd941d75d47198179b8cfbb13e09cdbe464cfa51d63e8eb8cbeee`。每批两对，两侧均使用原版 A。按 `sample="$R" python3 -B "$R/analyze-matrix.py" aa 5` 汇总到 `measures/matrix-aa-05.{pairs,order,summary}.tsv`。300 个场景进程、60 段 60 秒真实录制，全部完成，未发生重试。

| 对 | 先后 | 左等待 s | 右等待 s | 左进程时长 s | 右进程时长 s |
| ---: | --- | ---: | ---: | ---: | ---: |
| 1 | AB | 110.220 | 100.276 | 304.970 | 294.826 |
| 2 | BA | 113.013 | 103.147 | 310.101 | 297.601 |
| 3 | BA | 118.134 | 116.670 | 315.297 | 311.934 |
| 4 | AB | 122.151 | 99.791 | 318.083 | 293.640 |
| 5 | AB | 100.637 | 106.071 | 294.754 | 300.963 |
| 6 | BA | 109.952 | 112.000 | 305.859 | 306.885 |
| 7 | BA | 102.107 | 102.828 | 298.102 | 297.306 |
| 8 | AB | 107.172 | 101.046 | 302.041 | 295.878 |
| 9 | AB | 116.556 | 109.766 | 312.392 | 305.359 |
| 10 | BA | 116.453 | 126.755 | 312.817 | 323.066 |

左、右中位等待 111.617 / 104.609 s，比值 1.067，`p95(|右/左−1|)` 为 18.31%。只有 5 个独立启动批次，同版都出现看似提升的偏差。不会将这个偏差从候选成绩中扣除。整轮主、子进程合计 CPU 相对差的 p95 为 3.03%，主进程最大 RSS 为 11.66%，全程最长 GUI 心跳间隔为 16.56%。进程时长含固定录制内容、准备、附加验证和清理，左右中位 307.980 / 299.282 s。

稀疏与叠放编辑的等待相对差 p95 分别为 25.54% 和 21.28%，120 次悬停投递的绘制次数中位数均是 121。自动长图滚动阶段的 20 次最短耗时 1102.762 / 4134.557 ms，高于两段名义等待。两版合并后的所有观测均低于 127 秒，即使只保留名义等待，这批逐次上界也都低于 25 倍。尚缺的实际桌面、暖缓存与系统资源层仍单列。
