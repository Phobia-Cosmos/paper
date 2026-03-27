# 第一轮上板执行手册（BTB/IBP v1）

Date: 2026-03-04

本手册给出最短可执行流程，用于在 `hotspot-riscv` 上跑第一轮逆向扫描。

---

## 1. 前置准备

1. 登录开发板并进入仓库目录。  
2. 固定 CPU 负载尽量干净（关闭无关压力任务）。

建议：

```bash
uname -a
cat /proc/sys/kernel/perf_event_paranoid
```

---

## 2. 构建实验程序

```bash
cd <repo_root>/04_predictor_reverse_engineering
make clean
make
```

预期：生成
- `bin/exp_btb_index_v1`
- `bin/exp_btb_replacement_v1`
- `bin/exp_ibp_history_v1`

---

## 3. 跑 BTB 第一轮

```bash
./scripts/run_btb_round_v1.sh
```

输出目录：`results/btb_round_<timestamp>/`

重点文件：
- `btb_index_*.csv`
- `btb_replacement_v1.csv`
- `btb_index_1_analysis.txt`

---

## 4. 跑 IBP 第一轮

```bash
./scripts/run_ibp_round_v1.sh
```

输出目录：`results/ibp_round_<timestamp>/`

重点文件：
- `ibp_target_scan_h0/h1/h2.csv`
- `ibp_site_scan_h0/h1/h2.csv`
- `*_analysis.txt`

---

## 5. 结果快速判读

### 5.1 BTB

- 看 `btb_index_1_analysis.txt` 的 top delta 是否有重复高分候选。
- 看 `btb_replacement_v1.csv`：
  - `ABC_V - BASE_V` 是否显著上升；
  - `ABC_A` 与 `ABC_B` 是否出现不对称（替换线索）。

### 5.2 IBP

- 比较 `history_mode=0/1/2` 下 top 冲突是否明显变化。
- 若变化大，说明 history 参与索引/标签的概率高。

---

## 6. 下一步

1. 用 BTB 高冲突候选做固定 A/B/C 多轮复测（换 victim 重复）。
2. 对 IBP 做二维扫描（固定 victim_site，分批扫描 train_target 组）。
3. 进入 VA/上下文验证（双映射 + 跨进程）。

