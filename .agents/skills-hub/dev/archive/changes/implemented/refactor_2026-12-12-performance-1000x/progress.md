# 实施进度

## 2026-12-17 阶段归档

`refactor` · `implemented` · 原目录 `.agents/skills-hub/dev/changes/2026-12-12-performance-1000x/` · 归档目录 `.agents/skills-hub/dev/archive/changes/implemented/refactor_2026-12-12-performance-1000x/`

按用户要求归档已实施的编辑器优化。依[规格](spec.md)的停止条件，**整体 1000 倍未达成，当前路线已停止**。仅 X11 两项自动滚动的串行等待就需 5.176 秒，超过该层加速千倍后的整轮预算 92.523 毫秒。[最终复测](evidences/13-integrated.md#重叠回退修正和复测)只支持局部收益。跨平台、冷热层和资源验收仍有缺口，[重启条件](review.md#windows-复核与停止决定)保持不变。

复盘将[性能验收方法](../../../../notes/context/performance-acceptance.md)纳入项目知识。保留悬停和局部刷新优化及密集重叠回退，未采用的实验与中断样本仅作历史证据。归档时修正跨目录链接、Linux 文件提交实现的路径及重放入口。

## 冻结输入复验

用 Python 3.12 或更高版本从保留 `7b11cf0` 历史的仓库根运行。当前测试页和构建清单已变化，须隔离旧驱动并保留原始摘要检查。归档复核通过 40 个文件，整轮保留 8 对完整 A/B。原机二进制和视频夹具缺失，无法凭此重跑产品。

```sh
python3 - <<'REPLAY'
import io, os, subprocess, sys, tarfile, tempfile
from pathlib import Path

script = Path('.agents/skills-hub/dev/archive/changes/implemented/refactor_2026-12-12-performance-1000x/source/replay_region8.py').resolve()
git_dir = subprocess.check_output(['git', 'rev-parse', '--absolute-git-dir'], text=True).strip()
with tempfile.TemporaryDirectory() as tmp:
    files = subprocess.check_output(['git', 'archive', '7b11cf0', 'tests/qt/performance',
                                     'tests/qt/scroll_page.h', 'build/cmake/tests.cmake'])
    with tarfile.open(fileobj=io.BytesIO(files)) as stream:
        stream.extractall(tmp, filter='data')
    subprocess.run([sys.executable, '-B', script], cwd=tmp, env=dict(os.environ, GIT_DIR=git_dir), check=True)
REPLAY
```

## 实施记录

[计划与依赖](plan.md) · [规格](spec.md) · [研究基线](measurements.md) · [审查](review.md)

**尚未达到整体 1000 倍。** 基准为同步后的 `main` 即 `2f0b7d2b8a185b9d7abab6f5487a3c2a43c89ddb`。用户授权实施后要求暂停并推送阶段提交 `ff0037a`，随后要求继续。下表按实测更新。

| 票据 | 状态与依据 |
| --- | --- |
| 01 | [X11 两次与六次追加已各跑 10 对 A/A](evidences/01-baseline.md)。旧剪贴板和错误记录被拒绝 |
| 02、03、04、06 | [编辑](evidences/02-editor-cost.md)、[复制](evidences/03-copy-cost.md)、[桌面生命周期](evidences/04-desktop.md)及[历史](evidences/06-history-cost.md)已在 X11 跑通，协议 3 已补齐剪贴板尺寸、文字、稳定路径和历史动态封面的核对 |
| 05 | [实时录制、两种停止出口和完整解码](evidences/05-recording-cost.md)已在 X11 跑通。原计时驱动曾跳过输入时点，已按固定时间表逐次投递 |
| 07 | [可达性与筛选](evidences/07-ceiling.md)。X11 两项自动滚动合计名义下界 5.176 秒，已超过同层千倍允许的整轮时间 |
| 08–12 | [08 悬停](evidences/08-hover.md)和[09 局部重绘](evidences/09-region.md)进入整合。发现并修正缩放错列、曝光后手柄恢复及短暂输出多余的刷新。最新画布通过 9 档缩放的 17793 个原版检查点和 840 次 4K 整幅对照。[11 存储量与上限回归，已撤回](evidences/11-png.md)。10、12 未入选 |
| 13 | [组合验证](evidences/13-integrated.md)已过 core 44 项、Qt Debug 与 Release 各 99 项、生产预设 124 项和 Rust 7 项。原版授权首帧崩溃已修复，[7 个真实流场景](tasks/13-integrated.md#集成前发现的稳定性阻碍)、Wayland 窗口挂接、独立复制、手动长图、重复关闭与同目录回退均通过。音频有间歇性失败，最近完整一轮 6/6。见[阶段提交的双平台 CI](evidences/13-integrated.md#阶段提交的原生验证) |

## 独立性能对照

- 阶段提交 `ff0037a` 的 [Linux X11 新进程 100 对](evidences/13-integrated.md#x11-新进程层-100-对结果)等待中位数 92.523 → 50.365 秒，约 1.837 倍。用户中断第 12 批，[第 19 批长图超时](evidences/13-integrated.md#第-19-批长图回执超时)一次，均保留原件并整批按原种子重跑。对照同时发现[单条批注的额外绘制](evidences/08-hover.md#输出诊断所见)。
- 修正后的 `region8` 复验使用[单独的样本和冻结清单](evidences/13-integrated.md#修正后的复验安排)。Linux 生产测试 124 项，Qt Debug 和 Release 各 99 项，九档缩放、回退演练和输出事件复核均通过。2026-12-13 04:19 UTC 启动复测，结果与上版分列。

Windows 与 Wayland 的同机整套配对、冷热层、全资源和实机输入仍有缺口。未据局部收益计算全平台成绩。

## 2026-12-14 Windows 复核

依规格的必要成本停止条款，**千倍目标未达，停止当前路线**。旧机 region8 只保留 8 对完整对照，不与新机合并。Windows 新测发现并修正重叠图形裁剪回退，最终 10 对编辑三项中位等待 23.730 → 18.726 秒。[逐对结果、测试与限制](evidences/13-integrated.md#重叠回退修正和复测) · [停止和重启条件](review.md#windows-复核与停止决定)。未测层和资源验收维持未勾选。按本轮新授权准备 v0.0.2，发布说明只列实际行为变化。

## v0.0.2 发行回执

[正式候选 49214210378](https://github.com/NAMEWTA/huhucapture/actions/runs/49214210378) 对应提交 8c8c80f2a21833bf7341b82af1b345acf5ecf4c0，聚合制品 16724059104。Windows、Linux 安装和生产 Qt 关于页各自两包下载通过。Linux MP3 兼容任务首次安装依赖时软件源返回 403，原运行仅重试失败项后解码及汇总成功。[Qt](https://github.com/NAMEWTA/huhucapture/actions/runs/49214210441)、[原生 GIF](https://github.com/NAMEWTA/huhucapture/actions/runs/49214210461)、[视频](https://github.com/NAMEWTA/huhucapture/actions/runs/49214210417) 均在相同提交通过。

[发布工作流](https://github.com/NAMEWTA/huhucapture/actions/runs/49230290350) 于 2026-12-14 06:53 UTC 公开 [v0.0.2](https://github.com/NAMEWTA/huhucapture/releases/tag/v0.0.2)。06:56 UTC 以 dev-verify-public-release 的 verify.py、相同来源 SHA 和 --expect-latest 复核。Release ID 481215710，最新版，14 项资产摘要一致，四个安装包和两份清单均重新下载核验。[公开清单原件及回执](source/public-v0.0.2.zip)。本次只补记发行证据，不移动标签。
