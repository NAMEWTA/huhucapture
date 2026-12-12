# 08 悬停更新与交互成本

[任务](../tasks/08-hover.md) · [对照输入](02-editor-cost.md) · [入选理由](07-ceiling.md) · [测试说明](../../../../../docs/performance.md)

## 改动与行为证据

在 [画布](../../../../../src/ui/qt/EditorCanvas.cpp) 上，每次有效移动仍按活动图形从上至下命中，并按当前手柄设置光标。只有空闲移动前后悬停对象相同且不需恢复滚轮手柄时，省去此次更新请求。原有待处理更新、失焦、拖动、离开和操作完成逻辑保留。没有节流计时器、持久缓存或跨事件的额外图形引用。

- 先在产品原版执行新增 [hoverUpdates](../../../../../tests/qt/editor_component_tests.cpp)。`08-red-tests.log` 在连续两个背景点报 `moving through empty space should not repaint the document`。测试在同一顶层画布投递移动并冲刷已入队的 `UpdateRequest`，分别看请求与绘制。原版的测试前序通过。
- 改动后 `08-green2-tests.log` 中 8/8 通过。相同手柄不发起重绘，换手柄仍能改变光标，目标变化会绘制，旧更新不会被吞掉，连续序号滚轮后的首次移动恢复手柄，撤销和重做可用。
- 在 `QT_QPA_PLATFORM=offscreen` 额外执行 `QT_SCALE_FACTOR=1` 和 `2` 均通过。125% 和 150% 在此版本和原版都卡在较早的 `imageFrame` 边框对照，未到达新增检查。按 [稳定性验证](../tasks/13-integrated.md#集成前发现的稳定性阻碍) 另行排查，不省略失败样本。

## 重放

沿用 [隔离环境](../measurements.md#复现入口)。`R` 为 `temp/dev/2026-12-12-performance-1000x` 的绝对路径。两份 `desktop_performance` 均链接相同 Qt 6.12.1 RelWithDebInfo 生产库组合，只相差 `08-hover.patch`。在基准代码上保留相同的测试驱动，分别构建并复制二进制。`08-frozen2.sha256` 保存构建与 C++ 源摘要。A `original2` 为 `4ff4792496efcc249a64d83fc9a9fd0725062ecc0b4f7381c2c8fd1a966599b8`。B `hover2` 为 `68b49843c92318d95fe964fc92080f210bab4f8ee584d5ad12e289c7eb5efc9b`。

```bash
cmake --build "$R/app" --target qt_editor_components desktop_performance --parallel 2
ctest --test-dir "$R/app" -C RelWithDebInfo --no-tests=error --output-on-failure \
  -R '^(qt_editor_components|annotation_regions|editor_document|qt_annotation_render|qt_editor_preferences|history|mosaic_pixels|performance_report)$'
xvfb-run -a -s "-screen 0 3840x2160x24 -nolisten tcp" env QT_QPA_PLATFORM=xcb \
  python3 -B tests/qt/performance/compare.py "$R/measures/08-ab.jsonl" \
  --isolated --a "$R/original2" --b "$R/hover2" --pairs 5 --seed 20261212 \
  --cases editor-small editor-sparse editor-overlap notes-1 notes-10 notes-50
```

重跑需更换记录文件名。复核旧样本可用 `python3 -B tests/qt/performance/compare.py "$R/measures/08-ab.jsonl"`，驱动摘要 `9666e2cb4d751119a9964797a7f9a9b4ee387e2b3f17b45b7a82a4d05c6e1e34`。

## 5 对探索结果

`08-ab.jsonl` 摘要 `8ba5a3763d8eab478974aa28eb01a1064df4e2252fc264114a32f08f2b033451`。先后次序 BA、AB、BA、AB、AB。60 个进程全部通过，各对成品逐像素摘要一致。完整极值和 p95 在 `08-ab.txt`，分段与资源在 `08-ab.tsv`。下表等待单位为 ms。

| 场景 | 原版中位 | 候选中位 | 中位比与配对 95% 区间 | 原版 / 候选 p95 |
| --- | ---: | ---: | --- | --- |
| 10 个图形 | 4242.9 | 2205.0 | 1.924 [1.466, 2.109] | 4549.4 / 3051.5 |
| 1000 稀疏 | 11818.0 | 8770.6 | 1.347 [0.931, 1.764] | 13698.2 / 12692.9 |
| 1000 叠放 | 89634.8 | 71366.4 | 1.256 [1.124, 1.408] | 113204.2 / 80423.3 |
| 1 / 10 / 50 批注 | 238.9 / 396.0 / 1326.4 | 218.1 / 380.2 / 1181.2 | 三项区间均跨 1 | 377.8 / 492.9 / 1659.2 对 258.7 / 448.4 / 1409.4 |
| 先求和的编辑轮次 | 108507.1 | 83064.1 | 1.306 [1.145, 1.390] | 132022.7 / 98281.7 |

小、稀疏、叠放各 120 个悬停输入，绘制中位数均从 121 到 48。悬停分别从 2830.6 到 1006.9、4321.2 到 1629.7、33531.4 到 12157.0 ms，改善大于前一批同版校准波动。六项主进程合计 CPU 中位数 106.757 到 84.298 秒，减少 21.0%。单进程 RSS 峰值的轮次中位 248.2 到 248.4 MiB。先前 A/A 只有 5 对且协议版本不同。单轮等待降低 23.4% 仍在上一批同版最差 25.4% 波动内。共享主机存在长时间停顿，轮次最大心跳中位 562.6 / 579.3 ms，B/A 单侧上界 1.116。稀疏和批注的等待、心跳等仍达不到排除 5% 退化的精度。

### 处置

悬停的绘制成本与 10 图形完整任务均越过试验门槛，**保留到下一次独立整合验证**。没有宣告全部退化检查通过。另发现输出期间重绘会隐去手柄，回到相同目标时新分支可能漏画。`13-frame-dpr-*.log` 在四个缩放值下都复现。补充在恢复交互时请求有需要的悬停或面板手柄更新。`08-restore-green-tests.log` 8/8，四个缩放值都通过。保留 `hover3` 供 09 配对，`08-frozen3.sha256` 同时登记独立的原生采集修复。此版本需要重新测量，不沿用 `hover2` 的成绩。

叠放时仍有撤销 26114、重做 25697、拖动 5315、成品 788 ms 的单项中位成本。原版撤销与重做各 23706 / 22952 ms，单项点值变慢，尚不能归因为代码变化。该段仍全量绘制，是 [09](../tasks/09-region.md) 的下一次独立试验。

## 组合版复验

[候选的逐步对照](09-region.md#组合版的逐步对照)覆盖每个 120 点悬停序列、交替改变矩形角点和历史切换，包含像素、图形数和光标。`13-final-app-tests.log` 的 `qt_editor_components`、`qt_editor_preferences`、`history` 通过。前者检查了 6 次连续滚轮后的实际半径和首次移动后的手柄、选中面板、IME、文本撤销与删除、失焦和编辑历史。`13-protocol3.jsonl` 在两端复核 1、10、50 项批注以及 10 和 1000 图形交互。高重叠与稀疏的组合统计另归[任务 13](13-integrated.md#x11-组合对照的预注册)。
