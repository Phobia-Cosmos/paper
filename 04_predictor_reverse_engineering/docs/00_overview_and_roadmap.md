# C910 分支预测结构逆向路线图（Phantom/RISC-V）

Date: 2026-03-04
Owner: reverse-analysis workspace (`04_predictor_reverse_engineering`)

---

## 1. 现有信息总结（基于你提供的手册片段）

### 1.1 结构与作用

1. **BHT (Branch History Table)**
   - 作用：条件分支方向预测（taken / not-taken）
   - 规模：64KB（bi-mode）
   - 索引线索：分支历史 + 当前分支指令 PC
   - 相关指令：
     - `BEQ, BNE, BLT, BLTU, BGE, BGEU, C.BEQZ, C.BNEZ`

2. **Branch and Jump Target Predictor（可视作 BTB/BJTP）**
   - 作用：分支/跳转目标地址预测
   - 规模：1024 entries，2-way
   - 索引线索：使用当前分支指令 PC 的部分位（文档还提到低位参与选择/替换）
   - 相关指令：
     - 条件分支：`BEQ, BNE, BLT, BLTU, BGE, BGEU, C.BEQZ, C.BNEZ`
     - 直接跳转：`JAL, C.J`

3. **IBP (Indirect Branch Predictor)**
   - 作用：间接分支目标预测（同一分支可对应多目标，结合历史区分）
   - 相关指令：
     - `JALR`（rs1 != x1/x5）
     - `C.JALR`（rs1 != x5）
     - `C.JR`（rs1 != x1/x5）

4. **RAS (Return Address Predictor)**
   - 作用：函数返回地址预测（call push / return pop）
   - 容量：12 级嵌套
   - call 指令：`JAL, JALR, C.JALR`
   - return 指令：`JALR, C.JR, C.JALR`（具体 push/pop 由 rd/rs1 组合决定）

5. **Fast Jump Target Predictor（IFU L1）**
   - 作用：连续跳转时降低前端跳转损耗
   - 相关指令：条件分支 + `JAL/C.J` + 函数返回类

### 1.2 与 Phantom 研究的关系

- PHANTOM 关注的是：**训练导致前端沿“错误/不匹配 branch source”进行取指/译码/可能执行**留下的微架构痕迹。
- 它不等于 prefetch：
  - prefetch 是“提前搬运 cache line”；
  - phantom 是“控制流预测错误引发的投机路径前进”。

---

## 2. 为什么必须先逆向 index/replacement

如果目标是“高置信度构造 eviction set 并做可重复攻击/验证”，必须回答这 4 个问题：

1. **索引（index）**：哪些 PC 位/历史位决定 set。
2. **标签（tag）**：哪些信息参与命中判定（PC 高位？历史？上下文标识？）。
3. **替换策略（replacement）**：2-way 下是 LRU / pseudo-LRU / 其他策略。
4. **上下文隔离属性**：是否包含进程/地址空间区分（影响跨进程污染）。

没有这些信息，只能做“启发式冲突”，无法稳定复现。

---

## 3. 关于“是否基于虚拟地址 index”

当前只能给**研究假设**，不能直接当结论：

- 前端预测器通常会使用取指时可见的 PC 位（常表现得像 VA 低位）做索引。
- 但是否还混入 ASID/上下文信息、是否有其他 hash/tag，必须实验验证。
- 因此本项目把“VA-only / VA+context / 其他混合”作为待验证对象，不预设结论。

---

## 4. 分阶段研究路线（可执行版）

### Phase 0：测量基线校准（先保证统计可信）

目标：得到稳定的 timing/计数通道与噪声模型。

- 固核：`taskset -c 0`
- 计时后端：优先 `rdcycle`，否则 `perf_event cycles`，否则 `rdtime`
- 统计：至少输出 `mean/p50/p90/p99/stddev`
- 每组 N>=50 独立样本；每样本内有 warmup + measure

交付：`04_predictor_reverse_engineering/docs/01_baseline_protocol.md` + `04_predictor_reverse_engineering/results/baseline/*.csv`

### Phase 1：BTB/BJTP 容量与冲突粗定位（不强依赖位反推）

目标：先确认 1024/2-way 的“可观测容量拐点”。

- 固定 victim 跳转点，扫描 attacker 集合大小 K
- 观测 victim probe 延迟随 K 的曲线
- 检查 K 在 2-way/总容量附近是否出现明显退化

交付：`02_btb_capacity_scan.csv`

### Phase 2：BTB/BJTP 索引位反推（核心）

目标：反推出“同 set 冲突”的 PC 规律。

- 生成大量地址可控、对齐可控的 jump stubs（已在 `02_channels_and_primitives` 有前版）
- 固定 victim，扫描 attacker PC
- 对 `delta(attacker->victim)` 做周期与 residue 分析
- 二次实验：改变 stub 间距/对齐，验证候选位段是否稳定

交付：`03_btb_index_hypothesis.md` + `03_btb_conflict_map.csv`

### Phase 3：BTB/BJTP 替换策略反推

目标：判定 2-way 下替换策略。

- 先找同 set 的 A/B/C
- 序列测试：`A,B,probeA`、`A,B,C,probeA/ probeB`、`A,B,A,C,probeB` 等
- 比较被驱逐概率，拟合 LRU / pseudo-LRU / RR

交付：`04_btb_replacement_model.md`

### Phase 4：IBP 索引与“历史参与方式”反推

目标：确认 IBP 是否/如何依赖 branch history。

- 固定同一 `jalr` call-site，构造多目标集合 `{T0,T1,...}`
- 使用不同历史模式 H（例如 H1=always taken path, H2=alternating path）
- 比较在同 target 下，H 改变是否导致命中/冲突图谱变化
- 扫描不同 call-site PC，找“PC 位 + history”组合规律

交付：`05_ibp_history_interaction.md` + `05_ibp_conflict_map.csv`

### Phase 5：VA/上下文属性验证

目标：验证是否纯 VA index、是否跨进程共享污染。

- 同进程双映射（同 PA 不同 VA）
- 跨进程同偏移映射
- fork 前后训练/探测对照

交付：`06_addressing_and_context.md`

### Phase 6：自动化 eviction set 构造器

目标：从“候选地址池”自动收敛出稳定 eviction set。

- 基于冲突打分 + delta-debugging
- 目标指标：驱逐成功率、重复性、跨轮稳定度

交付：`07_evset_builder.md` + `results/evset/*.json`

### Phase 7：回到 Phantom 假设验证

目标：验证“mismatch 在 decode 前后短窗口内可留下 IF/ID 痕迹”。

- 训练 source type A，victim 放置 type B/非分支
- 先测 I-cache（fetch），再尝试 D-cache（execute）
- 把“仅 IF/ID 可见”与“到 EX 可见”分开报告

交付：`08_phantom_validation.md`

---

## 5. 指令分类（用于实验矩阵）

### 5.1 会直接与预测结构交互的指令

- 条件分支：`BEQ/BNE/BLT/BLTU/BGE/BGEU/C.BEQZ/C.BNEZ`
- 直接跳转：`JAL/C.J`
- 间接跳转：`JALR/C.JR/C.JALR`

### 5.2 非分支指令（作为 mismatch victim 候选）

- 算术逻辑/移位/比较
- Load/Store
- CSR/system
- 其他常规非控制流指令

---

## 6. 当前立即执行策略（本轮）

1. 复用 `02_channels_and_primitives` 的计时后端与 BTB stub 思路，在 `04_predictor_reverse_engineering` 下建立独立实验框架。
2. 先做 **BTB index/replacement v2**（统计与对照更严格）。
3. 再做 **IBP history-interaction v1**（单 call-site 多目标 + 历史模式）。

---

## 7. 判定标准（避免“看起来像”）

- 统计显著：多轮重复同向，且效应量超过噪声带。
- 可复现：重启进程/重绑核后结论保持。
- 可解释：同 set / 不同 set 行为符合统一模型，不只单点峰值。
- 可迁移：参数变化（训练次数、对齐）后规律不崩。

