# 01 开发板使能与基础能力确认

这一阶段现在只保留**对当前 C910 / Phantom 主线仍然直接有价值**的内容。

## 当前保留

- `c910_board_probe/`
  - `/dev/cache_ops` 内核模块与接口
  - 缓存指令权限验证
  - 基础缓存结构/刷新验证
  - C910 缓存与内存子系统参考文档

## 已归档

- `archive/perf_timing_baseline_legacy_20260316/`
  - 早期为了绕过“旧固件下 rdcycle 不走字”而写的 perf/rdtime 基线代码
  - 现在已经被官方固件 + `perf+mmap+rdcycle` 路径取代

- `archive/predictor_ablation_legacy_20260316/`
  - 早期 OpenSBI predictor on/off A/B 基准
  - 对当前 train/victim 矩阵与 IF 通道实验的直接启发有限，保留为历史记录即可

## 当前建议阅读顺序

1. `c910_board_probe/README.md`
2. `c910_board_probe/docs/01_cache_enablement_summary_20260316.md`
3. `c910_board_probe/docs/c910_memory_subsystem.md`
4. `c910_board_probe/docs/c910_cache_complete_reference.md`

## 关于计时方式

`01_board_enablement/` 里历史上有大量“因为 rdcycle 失效而退回到 rdtime/perf read”的代码。  
这些内容现在**不再作为活跃代码路径**维护。

当前活跃实验统一以以下路径为准：

- `02_channels_and_primitives/` 的共享 `timer_backend`
- `03_train_victim_matrix/` 的 `perf+mmap+rdcycle`
- `05_spectre_v1_validation/` 的 `perf+mmap+rdcycle`
- `06_external_retests/` 中的修正版复测

换句话说：

> 对当前仍在跑的代码，应该优先使用新的 `perf+mmap+rdcycle`；  
> 已归档的历史 enablement 代码不再逐个改写。
