# 11 快速 PNG 参数淘汰

[任务](../tasks/11-png.md) · [编码成本](03-copy-cost.md) · [共享归档](../../../../../../../../src/services/media/MediaArchiveService.cpp)

**决定保留原有编码参数。** 试验仅在新图复制所用的 `StagedPngWriter` 上为 Qt 6.12.1 的 `QImageWriter` 增加 `writer.setCompression(11);`。普通另存、历史和视频不变。保存独立候选后反向应用 `11-png.patch` 并以 `git diff --exit-code -- src/services/media/MediaArchiveService.cpp` 核对无残留差异。

## 文件上限反例

`R` 与依赖环境见 [复测入口](../measurements.md#复现入口)。`inspectPNG.cpp` 的 SHA-256 为 `73733e46fb514e975d5a36f8b029ade1213b1db209d4de53ad44dc5415e7064d`。分别链接原版和候选的实际归档服务。对同一张直通 alpha、sRGB、横纵均为 4000 dots/m 的图，先取得默认 Qt 流与显式参数流。在生产入口要求成品与内存中交付的流逐字节等于各自预期。完整解码后比较像素、色彩空间和两轴分辨率。再将 `Limits.maximumFileBytes` 单独设为原版文件的实测长度。这个自定义预算只作边界检查，没有改变生产上限。

| 输入 | 默认 B | 候选 B | 上限等于默认长度时 |
| --- | ---: | ---: | --- |
| 1920×1080 半透明渐变及分块 | 29824 | 77993 | 默认成功，候选预算错误 |
| 1920×1080 单列中英文 | 111543 | 137847 | 默认成功，候选预算错误 |
| 1280×2400 多列长图 | 258191 | 309252 | 默认成功，候选预算错误 |

`11-inspect-default.log` 与 `11-inspect-candidate.log` 证明插件确实改变输出，且每次同版成品与交付相同。预算拒绝后未发布记录。该反例和更高的真实存储量均违反保留条件。没有为了保留候选而放宽字节预算。对照片、慢盘及原生 Windows 的额外试验无法推翻已出现的失败，未执行。

## 真实流程复核

A 为 `region3`，B 为 `png1`，两份程序只差上述一行。SHA-256 依次为 `52e0c1749e794c1223e1f8641e0b28f94af89e179df3ce89a76c0af0993c3ec5`、`9884beecdfa7b99080e326209ec1282fb0815280251b94c66513f9c811802183`。`11-png-tests.log` 四项通过。

```bash
ctest --test-dir "$R/app" -C RelWithDebInfo --output-on-failure --no-tests=error \
  -R '^(qt_media_archive|qt_media_workspace|capture_workspace_tests|desktop_clipboard_x11)$'
xvfb-run -a -s "-screen 0 3840x2160x24 -nolisten tcp" env QT_QPA_PLATFORM=xcb \
  python3 -B tests/qt/performance/compare.py "$R/measures/11-ab.jsonl" \
  --isolated --a "$R/region3" --b "$R/png1" --pairs 5 --seed 20261212 \
  --cases copy-1080 copy-4k notes-1 notes-10 notes-50 scroll-save scroll-copy
```

`measures/11-ab.jsonl` 摘要 `a1dfffe584eea2da9eeabd70baced36f4fee9399165cbf74f7a60cdf6b35fe54`。`11-ab.txt` 给出极值和区间。5 对共 70 个进程全部完成，相同桌面，输出像素一致，接收器核对同次 PNG 字节。下表为新鲜进程中位等待和实际成品长度。

| 用例 | 原版 / 候选 ms | 原版 / 候选 B |
| --- | ---: | ---: |
| 文字截图 1080p | 136.7 / 124.9 | 157838 / 179706 |
| 高细节 4K | 2132.2 / 1703.4 | 28509775 / 28886448 |
| 单项批注 | 211.4 / 194.7 | 80531 / 115942 |
| 10 个批注 | 340.7 / 343.9 | 148679 / 185772 |
| 50 个批注 | 1237.5 / 1106.0 | 606419 / 755173 |
| 长图另存控制 | 1157.9 / 1153.6 | 17081 / 17081 |
| 长图复制 | 4260.2 / 4236.4 | 116657 / 331157 |

整组 9734.3 到 9036.5 ms，1.077 倍，探索性配对区间 [1.015, 1.134]。4K 复制 1.252 倍，即等待少约 20.1%，区间 [1.161, 1.410]。长图复制文件变为原先 2.84 倍；其等待比区间 [0.998, 1.105]。单次改善不能抵消确定的字节增长和边界失败。没有将这个参数计入后续性能数据。

## 恢复检查

撤回后全量重建生产应用和 `desktop_performance`。`13-restored-hashes.log` 中重建的驱动与原候选 `region3` 的 SHA-256 一致。对同样三个原输入及各自的字节上限重跑 `inspectPNG-restored -1`，`11-inspect-restored.log` 显示实际 29824、111543、258191 B，均与默认编码一致且在上限处耐久完成。`measures/11-ab.tsv` 还显示，七项主进程 CPU 合计中位 6.982 / 6.620 秒，单进程峰值 RSS 各轮最大值的中位数 361.71 / 362.45 MiB。节约 CPU 无法抵消对存储上限的破坏。
