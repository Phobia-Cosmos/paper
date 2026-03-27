# Mine-security-riscv-main 复测目录

本目录保存 2026-03-15 对开发板上：

- `/home/debian/Desktop/Mine-security-riscv-main`

所做的批量复测、Spectre 重点复测，以及与 `rdcycle` / I-cache 相关的分析。

## 主要文档

- `01_repo_full_rerun_and_spectre_if_analysis_20260315.md`

## 主要子目录

- `raw/`
  - 各个子实验的原始日志
- `scripts/`
  - `setup_mine_rerun.sh`
  - `run_mine_batch.sh`

## 相关补充

I-cache 的 `rdcycle` Prime+Probe 风格重复测试结果见：

- `../icache_rdcycle_primeprobe_20260315/`
