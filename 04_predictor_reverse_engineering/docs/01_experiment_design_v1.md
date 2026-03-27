# C910 预测结构逆向实验设计 v1

Date: 2026-03-04

本文件给出可落地的第一轮实验设计，目标是：
1) 明确 BTB/IBP 的 index 与 replacement 行为；
2) 为后续自动构造 eviction set 提供可验证输入；
3) 为 PHANTOM（decode-detectable mismatch）验证准备结构知识。

---

## 1. 测量基线（为什么必须先做）

### 1.1 原理

我们要测的效应通常很小（短窗口预测冲突），任何调度抖动都可能淹没信号。
基线实验的目的就是先估计“噪声地板”，避免把随机抖动误判为结构规律。

### 1.2 统一规则

- 固核：`taskset -c 0`
- 热身：每个 case 至少 1 次 warmup
- 每个 case 至少 60 个样本（建议 100）
- 统计输出：`mean, median(p50), p90, p99, stddev`
- 记录计时后端：`rdcycle/perf/rdtime/clock`

### 1.3 参考实现（已有）

- `02_channels_and_primitives/src/timer_backend.c`
- `01_board_enablement/perf_timing_baseline/cycle_framework_bench.c`
- `01_board_enablement/perf_timing_baseline/time_framework_bench.c`

---

## 2. BTB/BJTP 逆向实验

## 2.1 实验 A：alias 扫描（index 粗定位）

### 原理

固定 victim branch PC，遍历 attacker PC：
- 若 attacker 与 victim 落在同组/相关索引上，训练 attacker 会恶化 victim probe。
- 该恶化体现在 victim probe 时间上升。

### 方法

- 使用大量 64B 对齐 jump stubs（PC 可控）
- 输出 `delta = attack_probe - base_probe`
- 对 `delta` 做周期分析（`idx_delta mod P`）

### 判定

- 不看单个峰值，重点看跨轮重复高分 attacker 的稳定 residue。

## 2.2 实验 B：replacement 反推

### 原理

对 2-way 结构，用同组 A/B/C 构造驱逐序列：
- LRU 与 pseudo-LRU 在 `A,B,C` 后对 A/B 的驱逐概率不同。

### 方法

- 先从实验 A 提供的候选里选 A/B/C（同组）
- 运行固定序列并测 probe：
  - `A,B,probe(A)`
  - `A,B,C,probe(A)`
  - `A,B,A,C,probe(B)`
- 重复多轮，比较命中率差异

### 判定

- 若某类序列对特定元素稳定更差，可拟合替换策略。

---

## 3. IBP 逆向实验

## 3.1 实验 C：单 call-site 多目标容量/混叠

### 原理

IBP 为间接分支（`jalr`）预测目标，且可能依赖历史。
固定 call-site，增加训练目标集合大小 K，观察 victim target 预测退化曲线。

### 方法

- 一个固定 `jalr` call-site
- 多个对齐 target 函数
- 训练目标集合从 1 增到 N，probe victim

### 判定

- 出现容量拐点 => 单 call-site 目标记录能力有限（或替换开始明显）。

## 3.2 实验 D：history 参与方式

### 原理

若 IBP 使用分支历史离散目标，则同 call-site + 同 target 在不同 history 模式下表现应不同。

### 方法

- 在 train/probe 前插入可控历史模式：
  - H0: 稳定 taken
  - H1: 交替
  - H2: 伪随机
- 比较 `probe(victim)` 在 H0/H1/H2 下变化

### 判定

- 若 history 模式显著改变冲突/命中图谱，说明 history 参与 index/tag。

## 3.3 实验 E：多 call-site 索引分析

### 原理

如果只固定 call-site，很难拆分“call-site PC 位”和“target/hist”贡献。
需要多个 call-site 地址点做二维扫描。

### 方法

- 生成 `site_i`（每个内部一条 `jalr`，地址可控）
- 对 `(site_i, target_j)` 扫描
- 固定 victim site，找 attacker site 冲突图

---

## 4. “VA index”验证实验

## 4.1 实验 F：同 PA 不同 VA（双映射）

- 若行为随 VA 改变而明显变化，支持 VA 参与索引。

## 4.2 实验 G：跨进程同偏移

- 若跨进程仍能稳定污染，说明结构隔离弱或共享域大。

## 4.3 实验 H：fork 前后对照

- 观察 predictor 状态是否被继承/快速复用。

---

## 5. 实施顺序（本周执行建议）

1. 先跑 BTB alias 扫描（A）多参数复测。  
2. 用 A 结果筛同组候选，跑 replacement（B）。  
3. 跑 IBP 单 site 多目标（C），确认是否存在明显容量拐点。  
4. 在 C 基础上加入 history 模式（D）。  
5. 再扩到多 call-site（E）。

---

## 6. 输出目录约定（全部在 `04_predictor_reverse_engineering` 下）

- 文档：`04_predictor_reverse_engineering/docs/*.md`
- 原始数据：`04_predictor_reverse_engineering/results/<exp_name>/<timestamp>/*.csv`
- 日志：`04_predictor_reverse_engineering/logs/*.log`
- 可执行代码：`04_predictor_reverse_engineering/src/*.c` + `04_predictor_reverse_engineering/scripts/*.py`

