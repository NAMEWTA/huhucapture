# 基准证据与复测方法

2026-12-12 · [规格](spec.md) · [结论](breakthrough.md)

**这里保留规划阶段的 A 端记录。** 实施阶段的成对数据和已知缺口见[进度表](progress.md)及[组合验证](evidences/13-integrated.md)。 能确认真实控制器的固定等待、复制调用链和若干局部成本。整套操作的 `W_A`、正式 p95、候选比值、Windows 和实际 Wayland 数据都待测。下面的进程计时含驱动成本，不能充当操作本身的计时。文内实测值可独立复核，过程日志仅在本机忽略目录 `temp/skills-hub/dev/2026-12-12-performance-1000x/`。

## 版本与资源

| 项目 | 记录 |
| --- | --- |
| 代码 | `2f0b7d2b8a185b9d7abab6f5487a3c2a43c89ddb`，0.0.1，应用身份文件 `app/package/RelWithDebInfo/build-identity.json` 标明 `sourceDirty=true`。同步前已有本地技能改动。研究时未修改产品、测试或依赖 |
| 工具 | Ubuntu 26.04.1 amd64，内核 7.0.0-48-generic，GCC 15.2.0，CMake 4.1.3，Python 3.12.15，Qt 6.12.1，Rust 1.97.1。纯规则 Debug，生产目标 RelWithDebInfo，Rust release |
| 锁 | 依赖锁 SHA-256 `76cb313ce12179e14f18c63adf8baa4013c608c8e10beff9c871d486c28644c7`，Cargo.lock `0a3fc0022944da47eee73e388d803a797e6f3cccce52d0c647b5ac2fe5f93213` |
| 宿主 | i7-12700，可用 8 个逻辑 CPU，系统内存约 30 GiB。未独占，未改频率或电源模式。构建并发 2，实测与构建分开，计时串行。隔离 HOME/XDG、无用户桌面连接，每次原生测试使用独立 Xvfb |
| 限制 | 未清系统页缓存，存在其他工作负载。没有物理显示、原生 Wayland 授权、真实 Windows 剪贴板、真实音频设备、发行包或 4K 长时同机对照。此次不向外推断设备表现 |

## M1　原生自动滚动及成品

直接计时 [scroll_capture_tests](../../../../../../../tests/qt/scroll_capture_tests.cpp) 进程。真实 QWidget 显示按行列编码的图案，XTest 滚轮每次移动 24 行，生产控制器抓屏并拼接。选区 220×180，达到增加 48 行后停止，取消一次另存，再实际保存，核验唯一归档与另存文件的每个像素、色彩空间和关停排空。测试入口使用组件事件启动，后续滚轮来自原生适配器。计时含初始化、准备、截图取证、对话框、额外检查和退出，不含 Xvfb 启动。

| 指标 | 最小 | 中位 | 最大 |
| --- | ---: | ---: | ---: |
| 进程墙钟 s | 1.38 | 1.42 | 1.47 |
| 进程 user CPU s | 0.23 | 0.25 | 0.28 |
| 进程 system CPU s | 0.06 | 0.07 | 0.08 |
| 峰值 RSS KiB | 70,768 | 71,364 | 72,196 |

11/11 成功。墙钟原样本（秒）为 `1.44 1.42 1.38 1.39 1.47 1.43 1.38 1.43 1.40 1.43 1.38`。每次新目录内的 `scroll-complete.png` 均为 220×228，SHA-256 均为 `624e0559e11a08c26d6defdcd4d54fc169a96006f4e0c0c90ce5e497712b6b8b`。它是测试对已解码输出的再保存，原件及导出件另由测试逐像素比对。一分钟负载从 3.03 到 3.31。

**独立诊断。** 同一测试另跑一次 `strace`，同一滚动线程连续四次超时等待为 88.168、250.043、499.976、250.004 ms，共 1088.191 ms。它们与 [runScroll 和 delay](../../../../../../../src/app/ScrollController.cpp) 的 88、250、500、250 ms 及 [既有时序](../../../../../../../docs/scroll-capture.md#preserved-matching-and-timing) 对应。后续可中断等待未并入最低成本。诊断值不混入正式样本。按名义 1088 ms 不变，即使消除其余所有时间，本机该测试进程的中位加速上限约 `1420/1088 = 1.305×`。这只约束同工作量、同采样规则的这项测试。

## M2　复制与持久化

- 在 [capture_workspace_tests](../../../../../../../tests/qt/capture_workspace_tests.cpp) 的 60×40 实际桌面选区上，另用 GDB 对函数入口静默计数。首次 `CaptureSession::request` 后，工作线程依次进入 `archiveImage → QImageWriter::write → commitStaged → inspectPng → commitFileNoReplace → prepareArchivedImage`，各一次，GUI 线程进入 `SystemClipboard::publish → finish`。测试通过实际归档数、解码像素、当前剪贴板及退出检查。该测试的剪贴板回读位于同一进程。
- 同用例另一次 `strace` 观测到文件 `fsync`、`linkat` 发布、目录 `fsync`、删除暂存名及再次目录 `fsync`，均成功。三次同步在该追踪中分别约 3.133、1.124、0.794 ms。追踪器、文件系统、测试临时目录及小图都会影响结果。单次数据只用于确认顺序，不能拿来估计 Documents、4K 或 Windows 的份额。
- [desktop_clipboard_tests](../../../../../../../tests/qt/desktop_clipboard_tests.cpp) 的 X11 分支及单独追踪均通过。独立进程核对实际 PNG、文件和文本，`--read-shared-png` 比对共享编码字节。它从准备好的图像或归档出发。**两种测试不能拼成一条已计时的 J2**。仍须在同一请求上记录提交、耐久点、发布回执、独立进程读完及正确性。
- 以上支持「这次新截图仅一次 PNG 编码」，也说明完整回读与同步实际执行。缺少 1080p/4K、编辑与长图的同次阶段耗时，尚不能说编码、拷贝或磁盘哪项主导。

## M3　像素模型

复用 [现有驱动](../../../../archive/changes/implemented/refactor_2026-12-01-project-efficiency/bench/pixels.cpp)，直接链接本提交的模型。未运行带旧提交号的历史比较脚本。每项独立启动 15 次，三种用例逐轮循环换序，退出码全为 0，各用例输出长度与 FNV-1a 64 位值在 15 次中恒定。驱动本身先和独立期望逐字节比较。计时前后一分钟负载 6.04、6.12，含其他 Node 测试进程，未固定 CPU，波动不小。

| 计时对象 | 最小 / 中位 / 最大 ms | 输出字节 | FNV-1a 64 |
| --- | ---: | ---: | ---: |
| `mosaic` | 3.47646 / 3.83789 / 4.10348 | 5,316,943 | `8933578747040379045` |
| `scroll` | 17.7947 / 21.6570 / 25.6919 | 4,423,680 | `14147127345853634319` |
| `scroll-fuzzy` | 19.2198 / 23.3050 / 28.3347 | 4,423,680 | `3210348352048143822` |

- 马赛克为 1537×863，stride 额外 13 字节，块边长 12。每次进程内先预热一次，计 6 次核函数均值，排除还原输入、造期望与校验。另一次 `/usr/bin/time -v` 测得进程峰值 19,820 KiB。
- 长图用 1280×720、16 行页头，每步 24 行。计时包括 `begin`、6 次移动、6 次静止、`takePixels`，含每步正确性断言，排除造帧及最终比较。扰动版每行首像素红通道随帧变化，两种期望不同。两者模型采样容量从 3,686,400 到 9,297,920 字节，另次进程峰值分别 47,892 和 47,840 KiB。容量不是分配瞬间峰值。Linux 驱动的 Windows 工作集列固定返回 0，不能据此声称零内存。
- 两组长图分布重叠，无法据此把扰动搜索排在搬移之前。模型没有桌面、滚轮、预览、编码、发布与接收。M1、M3 尺寸和工作量不同，不能互减、相除或叠乘。

## M4　功能检查与异常

| 检查 | 实际结果 | 限制与处理 |
| --- | --- | --- |
| `core` 独立构建 | 44/44，21.27 s | 纯规则及构建契约 |
| `qt-application-linux` 构建及首次全套 | 完成 364 个构建步骤。首轮 121/123，50.65 s | `qt_hevc_inspection` 读不到清单，`qt_settings_autostart` 在检查子进程写出的 `--auto-start` 时失败 |
| 视频样本 | 复核已有 CI 样本的 FFmpeg 提交、15+10 项清单、逐文件 SHA-256，检查器另核对 x265 4.1 来源 | 早先的 `artifacts/video-fixtures` 仅有普通清单。没有生成、改写或跳过样本。只更换隔离构建的测试输入路径，重新构建显示 `ninja: no work to do.` |
| 自启动单独复核 | 同一二进制 CTest 30/30，另跑系统调用追踪 25/25 | [测试代码](../../../../../../../tests/qt/settings_controller_tests.cpp) 先等证明文件存在再读，子进程先创建后写入并 flush，存在观察空窗的可能。没有捕获首次失败的时序，根因未证实，不能宣称已修复 |
| 正确样本目录下全套复跑 | **123/123，49.52 s**，含两个首轮失败项、原生 X11 及离屏用例 | 这是一次开发构建回归。套件包含核心项，不能与 44 相加。也不能把两次测试总耗时的差当作提速 |

CI 样本 `manifest.json` 的 SHA-256 为 `6a2255597438db0fa094c907b00448318ef598de8a49133bc7d0636d3312f72f`，`hevc-manifest.json` 为 `8f546d58876585a43b0ae16855a29b87ac9efc5bf53568626280a0d9094ea4c3`。旧目录只提供测试数据，生成器与视频检查源码在两个提交间无差异。检查器要求 FFmpeg `946fcce07b6dcd0331c8cc609192aeff5e1924f8`。见 [视频样本说明](../../../../../../../docs/hevc-fixtures.md) 和 [真实检查入口](../../../../../../../tests/qt/video_inspection_tests.cpp)。

## M5　编辑器现有样本的覆盖范围

对 [qt_editor_components](../../../../../../../tests/qt/editor_component_tests.cpp) 再做一次离屏 GDB 调用计数，测试正常退出。27 次 `mouseMoveEvent`、38 次 `resolveHover`、33 次 `hitTest`、91 次画布 `paintEvent`。127 次 `EditorShape::paint` 中有 108 次来自画布、19 次来自导出。20 次 `renderSnapshot` 进入 20 次 `makePlan`，其中 19 次进入 `render`。套件包含故障和取消路径，不能从次数差推出遗漏输出。计数只描述本次测试，对话框、显式 grab 和事件合并也会影响调用次数。

这组场景合计只有 108 次画布图形绘制，**连一次 1000 图形全部遍历都没有覆盖**。它能作为正确性对照，无法替代 J4 密集交互实验。复现时用 `QT_QPA_PLATFORM=offscreen` 在 GDB 启动 `gdb -q -nh -nx -iex 'set auto-load off' --args "$R/app/qt_editor_components" "$R/native/trace-editor-checked/images"`（非空图片目录会触发额外的窗口抓图），按上列限定名设断点，逐次记录 `bt 3`，从调用者区分画布和导出，记录位于 `native/trace-editor-checked/gdb.log`。未使用断点时间估算性能。

## M6　不变量检查的覆盖与缺口

要保护的是长图只追加有效像素、历史标识不回绕、终结出错的录制不能归档。错误可能污染既有文件、让撤销指向另一个图形，或把不完整媒体当成成品。使用仓库已有 [形式化检查](../../../../../../skills/dev-formal-verify-image-storage/SKILL.md)，仅对基准做只读研究。

- `python3 -B .agents/skills/dev-formal-verify-image-storage/check.py` 退出 1，当前 Python 无 `z3`。另核对 [清单](../../../../../../skills/dev-formal-verify-image-storage/check.py)，其中 `platform/rust/src/receive.rs`、`services/transfer/ReceiveArchiveSink.cpp` 随上游移除。整包存在映射漂移，未运行算术证明、未推进任何同步基线。升级检查需单独对齐当前功能，并用约定的隔离环境重跑。不能把这个问题判为产品缺陷。
- 可执行的 C++ 子集与旧头 `d48674b1` 对照，所复制的 10 个文件和 `tests/scroll_capture_model_tests.cpp` 均无差异。使用相同的 [枚举器](../../../../../../skills/dev-formal-verify-image-storage/exhaustive.cpp)、[帧平面参照](../../../../../../skills/dev-formal-verify-image-storage/planes.cpp) 和守卫。每组依次运行正常、一次受控差错、恢复三种临时副本，退出码均为预期的 `0/1/0`，差错诊断文字均吻合。未改仓库源码或检查脚本。
- 马赛克 396,384 例、条带匹配 186,744 例、长图 6 组、历史 MAX−1 起发号至耗尽、录制结果 2,916 例、帧平面 980,100 例与极端负步幅均通过。对应对照可发现行少复制 1 字节、错误匹配位置、页头取错、ID 溢出、忽略首错及负步幅边界排除。小域和隔离初态只验证这些局部性质，未覆盖设备、并发活性、实际屏幕定位和文件耐久性。
- 原始记录在 `formal-check.log`、`formal-subset.log` 和 `proof-hashes.log`。本机 `check.py` 的 SHA-256 为 `6845d28c2bab68448fec534eb3b6df8610460ed2b34f0acba30d6a0f1af89591`。下面命令仅调用其中已有的六组 C++ 检查，先执行后文环境准备，并把 `sample` 指向独立的 `R`。

```bash
sample="$R"
python3 -B - "$sample" <<'PY'
import ast, pathlib, shutil, sys, tempfile
sys.path.insert(0, ".agents/skills/dev-formal-verify-image-storage")
import check
tree = ast.parse(pathlib.Path(check.__file__).read_text())
cases, = [ast.literal_eval(n.value) for n in ast.walk(tree)
          if isinstance(n, ast.Assign) and any(isinstance(t, ast.Name) and t.id == 'cases' for t in n.targets)]
assert len(cases) == 6
with tempfile.TemporaryDirectory(dir=sys.argv[1]) as tmp:
    folder = pathlib.Path(tmp)
    for name in check.FILES:
        (folder / name).parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(check.ROOT/"src"/name, folder/name)
    check.replace_once(folder/"core/HistoryStack.h", "nextId_{ 1 }", "nextId_{ UINT64_MAX - 1 }")
    for mode, name, before, after, diagnostic in cases:
        f = folder / name
        clean = f.read_bytes()
        check.run(check.compile_check(folder, "g++", mode), mode)
        check.replace_once(f, before, after)
        check.run(check.compile_check(folder, "g++", mode), mode, diagnostic)
        f.write_bytes(clean)
        check.run(check.compile_check(folder, "g++", mode), mode)
PY
```

## 复现入口

在仓库根目录执行。以下为本机命令整理，`R` 换成新的空目录。先按 [构建指南](../../../../../../../docs/building.md) 准备相同版本工具、Qt 私有头、中文字体、原生库、已有 Cargo 缓存、Xvfb 及两份清单。其他主机按 [CI](../../../../../../../.github/workflows/qt-application.yml) 指向其等价路径。本机 CMake 和 Ninja 取自原有 `artifacts/cmake/core/CMakeCache.txt` 中的工具路径，未使用其编译对象。初次配置未找到 XCB 扩展及可重定位 Qt pkg-config 前缀，补入现成的两个 `artifacts/downloads` 目录后在隔离构建目录重新配置。

```bash
set -eo pipefail
R="$PWD/temp/skills-hub/dev/2026-12-12-performance-1000x/replay"
cache=artifacts/cmake/core/CMakeCache.txt
if [ -r "$cache" ]; then
  toolbase=$(dirname "$(sed -n 's/^CMAKE_COMMAND:INTERNAL=//p' "$cache")")
  ninjabase=$(dirname "$(sed -n 's/^CMAKE_MAKE_PROGRAM:FILEPATH=//p' "$cache")")
  export PATH="$toolbase:$ninjabase:$PATH"
fi
cmake --version
ninja --version
F="$PWD/temp/skills-hub/dev/2026-12-04-huhucapture-v008/ci-video-fixtures"
export CARGO_HOME="$HOME/.cargo" RUSTUP_HOME="$PWD/.deps/rustup-pin"
export CARGO_NET_OFFLINE=true RUSTUP_AUTO_INSTALL=0 CARGO_BUILD_JOBS=2 PYTHONDONTWRITEBYTECODE=1
export QTDIR="$PWD/.deps/qt-sdk-pin"
export PATH="$QTDIR/bin:$PATH" CMAKE_PREFIX_PATH="$QTDIR"
export PKG_CONFIG_PATH="$PWD/artifacts/downloads/qt-archives/pkgconfig:$PWD/artifacts/downloads/support/pkgconfig:$PWD/.deps/portal-pin-retry/install/lib/pkgconfig:$PWD/.deps/pipewire-validation/install/lib/pkgconfig:$PWD/.deps/media-validation/install/lib/pkgconfig:$QTDIR/lib/pkgconfig"
export LD_LIBRARY_PATH="$PWD/artifacts/downloads/support/root/usr/lib/x86_64-linux-gnu:$PWD/.deps/portal-pin-retry/install/lib:$PWD/.deps/pipewire-validation/install/lib:$PWD/.deps/media-validation/install/lib:$QTDIR/lib"
export HOME="$R/home" XDG_RUNTIME_DIR="$R/run"
export XDG_CACHE_HOME="$HOME/.cache" XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share" XDG_STATE_HOME="$HOME/.local/state"
mkdir -p "$HOME" "$XDG_RUNTIME_DIR" "$XDG_CACHE_HOME" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_STATE_HOME"
chmod 700 "$XDG_RUNTIME_DIR"
unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS SESSION_MANAGER XAUTHORITY

cmake --preset core -B "$R/core"
cmake --build "$R/core" --parallel 2
ctest --test-dir "$R/core" --no-tests=error --output-on-failure
python3 scripts/build-native-rust.py --target-dir "$R/cargo" --evidence "$R/native-rust"
cmake --preset qt-application-linux -B "$R/app" -DHUHUCAPTURE_RUST_METADATA="$R/native-rust/build-info.json" -DHUHUCAPTURE_VIDEO_FIXTURES="$F" -DHUHUCAPTURE_OPENSSL_RUNTIME_DIR=/usr/lib/x86_64-linux-gnu
cmake --build "$R/app" --parallel 2
ctest --test-dir "$R/app" -C RelWithDebInfo --no-tests=error --output-on-failure -j1
ctest --test-dir "$R/app" -C RelWithDebInfo -R '^qt_settings_autostart$' --repeat until-fail:30 --output-on-failure
```

M1 与 M3 需在无其他本轮重任务时分别执行。M1 每次读 `time`（墙钟、user、system、RSS、退出码）并检查新图。M3 六列为 ms、初始容量、采样峰值、Windows 工作集、输出长度、摘要。诊断单独执行，不能混入计时。

```bash
set -e
for n in $(seq 1 11); do
  dest="$R/native/scroll-$n"
  mkdir -p "$dest"
  xvfb-run -a env QT_QPA_PLATFORM=xcb /usr/bin/time -f '%e %U %S %M %x' -o "$dest/time" "$R/app/scroll_capture_tests" "$dest" > "$dest/run.log" 2>&1
  grep 'PASS real native input/capture' "$dest/run.log"
  sha256sum "$dest/scroll-complete.png"
done

bench=.agents/skills-hub/dev/archive/changes/implemented/refactor_2026-12-01-project-efficiency/bench
g++ -std=c++20 -O2 -DNDEBUG -I src "$bench/pixels.cpp" src/capture/ScrollCaptureModel.cpp -o "$R/pixels"
cases=(mosaic scroll scroll-fuzzy)
for c in "${cases[@]}"; do /usr/bin/time -v "$R/pixels" "$c"; done
for i in {0..14}; do
  for j in 0 1 2; do
    c=${cases[(i+j)%3]}
    printf '%d %s ' "$((i+1))" "$c"
    "$R/pixels" "$c"
  done
done

for exe in scroll_capture_tests capture_workspace_tests desktop_clipboard_tests; do
  d="$R/native/trace-$exe"
  mkdir -p "$d"
  args=()
  if [ "$exe" = scroll_capture_tests ]; then args=("$d"); fi
  xvfb-run -a env QT_QPA_PLATFORM=xcb strace -ff -ttt -T -yy -s 60 -o "$d/trace" -e trace=futex,fsync,fdatasync,linkat,unlinkat,openat,execve "$R/app/$exe" "${args[@]}"
done
```

GDB 复核使用 `xvfb-run -a env QT_QPA_PLATFORM=xcb DEBUGINFOD_URLS= gdb -q -nh -nx -iex 'set auto-load off' --args "$R/app/capture_workspace_tests"`。按 M2 顺序对各入口设断点，记录线程号并继续，核查 PASS 和首次请求至 finish 的调用次数。自启动诊断在隔离目录执行 `QT_QPA_PLATFORM=offscreen strace -f -ttt -T -yy -s 65 -e trace=execve,openat,read,write,close,statx,newfstatat "$R/app/qt_settings_controller" --startup-only`，对照 `startup-proof.txt` 何时打开、写完及被读取。

原始入口为 `pixels.tsv`、`*.resource`、`native/scroll-*/`、`native/trace-*/`、`core-tests.log`、`app-tests.log`、`autostart-summary.txt`、`autostart-diag/` 和 `app-verified-fixtures-tests.log`。所有图像均来自隔离测试。其他工作区无需取得这些临时文件即可按上面的方法重测。

## 下一轮的统计方法

在 [票 01](tasks/01-baseline.md) 固定机器、用例和脚本后执行。每条记录包含构建身份、驱动版本、平台/缓存层、配对号、输入摘要、操作和请求 ID、单调起止、各阶段、输出摘要、失败与资源。至少保留每个样本和异常，不保存真实用户截图或剪贴板。

1. 同一基线交错跑至少 10 对 A/A，报告绝对相对差的 p95，作为每项噪声参考。另测时钟分辨率与驱动回环，分辨率或轮询间隔不足以识别目标差异就改进驱动并重取基线。追踪开销不从计时数字中武断扣除。
2. 比较前指定顺序种子、轮数及异常规则。每个分层平衡 AB/BA，按 [规格第 4 节](spec.md) 取样。计算 p95 用升序第 `ceil(0.95 n)` 项。若区间跨过无变化或效果落在 A/A 波动内，报告无法区分。试验后新增的输入另列探索组。
3. 以整轮 A/B 对为抽样单元，每平台和缓存层内有放回重采样 10,000 次，记录种子。每次重新计算各层总等待中位数比和跨层最小值。若同日样本相关，按独立运行批次分块，独立块太少则不作置信声明。报告中间 95% 区间，千倍判定用最小值分布的第 5 百分位。资源和长尾用 B/A 方向，按层内最不利值检查上界。多次试探之后，最后保留一批未用于选择方案的独立样本复验。
