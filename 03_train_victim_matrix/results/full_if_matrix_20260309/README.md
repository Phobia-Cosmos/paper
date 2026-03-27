# Full IF Matrix 结果目录（已清理）

本目录只保留 **Stage-03 当前仍需要引用** 的结果。

## 保留内容

### 1. 关键汇总

在 `summary/` 下保留：

- `fwab_shortlist_compare_20260309.{csv,md}`
- `full_if_matrix_screen_20260313_current_summary.{csv,md}`
- `full_if_matrix_screen_20260313_nowp_noprefetch_stable_summary.{csv,md}`
- `full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_summary.{csv,md}`
- `full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_r8_summary.{csv,md}`
- `focus_stability_20260313_r8x5_campaign_summary.{csv,md}`
- `focus_stability_20260313_r12x3_campaign_summary.{csv,md}`
- `focus_stability_20260313_probe32_r8x3_campaign_summary.{csv,md}`
- `focus_stability_20260313_3campaign_compare.csv`
- `focus_stability_20260313_outlier_report.csv`

### 2. 代表性 pretty 文件

保留少量 pretty 文件用于解释地址布局与 probe 几何：

- `full_if_matrix_screen_20260313_current__train_direct__victim_conditional_pretty.txt`
- `full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_r8__train_direct__victim_conditional_pretty.txt`
- `full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_r8__train_nonbranch__victim_ret_pretty.txt`

## `pretty.txt` 如何阅读

### Address Layout

显示：

- 训练源 A
- victim 入口 / victim 源 B
- victim 架构目标
- probe 目标 F

以及每个地址的：

- `set`：按 64B line 近似得到的 I-Cache set
- `pkt`：16B packet 编号
- `off`：line 内偏移

### Probe Geometry

显示 probe 区域：

- 起止地址
- 字节数
- 跨几条 64B line
- 覆盖哪些 set

这两部分用于检查：

1. A/B 是否真的低 12 位对齐；
2. source 是否真的落在 offset 60；
3. probe 是否足够大、是否跨多条 line；
4. 当前 case 是否存在明显的布局异常。

## 当前代码状态

从这一轮开始，基于 `nonbranch_train_if_runtime.c` 的 IF 实验还会额外输出：

- `l1i_read_access`
- `l1i_read_miss`

以及其它通用 perf 辅证项。  
旧 summary 文件仍然保留为历史结果；后续新跑出来的 CSV/summary 会同时带 timing 和 perf 两类信息。
