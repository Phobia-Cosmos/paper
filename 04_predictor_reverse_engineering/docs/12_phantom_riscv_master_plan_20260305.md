# RISC-V Phantom 可行性研究总路线（细化版）

Date: 2026-03-05  
Board: `hotspot-riscv` (C910)

---

## 0. 目标与论文 RQ 映射

最终目标：验证 **Phantom（decoder-detectable misprediction）** 在 C910 上是否可触发、可观测、可构造攻击原语。

- RQ1（触发）：哪些训练/受害指令类型组合会产生错预测？
- RQ2（原语）：即使不到 EX，是否能仅靠 IF/ID 痕迹构造可利用原语？
- RQ3（泄露）：原语可泄露什么信息（例如映射信息、内核地址随机化信息）？

---

## 1. 你之前工作的“定位图”（每一项在研究链路中的作用）

## 1.1 计时基线：`rdtime` / `rdcycle` / perf

作用：解决“我们能否稳定看到微小前端差异”这个前置问题。

- `rdtime`：通用、可移植，但粒度较粗（适合大样本统计）。
- `rdcycle`：理论更细，但受权限/频率漂移/核迁移影响，需要严格固定环境。
- perf counter：可提供“类型化事件”证据（如 branch miss），但可用性取决于内核与权限。

对应链路位置：**测量基础设施层（所有 RQ 的地基）**。

## 1.2 改 OpenSBI（`MHCR=0x17f` vs `0x10f`）

作用：构造“预测器增强 vs 预测器抑制”的 A/B 实验环境，验证预测结构是否真的影响性能。

对应链路位置：**验证“预测器确实在工作”这一必要前提（RQ1 之前的 Gate）**。

已完成证据：
- `01_board_enablement/predictor_ablation/results/opensbi_bht_btb_ab_20260305/summary/ab_compare_cases.md`

## 1.3 验证 I-cache Prime+Probe 可行性

作用：建立 IF 观测通道（论文 Figure 3 的 channel-1），后续可用于检测“是否发生了瞬态取指”。

对应链路位置：**RQ1/RQ2 的核心观测手段（尤其当 EX 不可见时）**。

## 1.4 BTB/BHT/IBP 结构逆向准备（index/replacement/history）

作用：提升训练命中率，构造稳定冲突地址与 eviction set，减少“没观测到是因为没冲突上”的歧义。

对应链路位置：**RQ1 的效率放大器 + RQ2/RQ3 的工程可行性保障**。

---

## 2. 当前状态（截至 2026-03-05）

## 2.1 预测器是否影响效率（已回答：是）

来自 A/B 固件：
- BHT 随机/可预测比值显著上升（off 更慢）
- BTB 相关跳转链路显著变慢（off）

见：`01_board_enablement/predictor_ablation/results/opensbi_bht_btb_ab_20260305/summary/ab_compare_cases.md`

## 2.2 训练 -> probe（Method-2）是否已有“瞬态痕迹”趋势

- 早期 5 轮 on/off 对比：on 有“attack 更快”的均值趋势，但存在离群轮。
- 我刚在网络恢复后补跑了 `0x17f` 下 10 轮复测：
  - `delta_mean = -1.111`，`ratio_mean = 1.000646`
  - 这轮趋势不再明显，说明当前 Method-2 **稳定性不足**，需要升级设计。

见：`02_channels_and_primitives/results/method2_train_probe_20260305/summary/method2_on_rounds10_recheck_summary.md`

---

## 3. 接下来总计划（按阶段推进）

## Phase A：测量系统固化（1~2 天）

目标：让每个结论都可复现，避免把计时噪声当成微架构效应。

任务：
1. 固核 + 固优先级 + 固参数模板（iters/reps/warmup/rounds）。
2. 所有实验统一输出：raw CSV + summary CSV + summary MD。
3. 统计统一用 mean + p50/p90/p99 + 轮间方差。

通过标准：
- 同一配置重复 10 轮，关键指标 CV 降到可接受范围（阈值写入报告）。

---

## Phase B：先把 BTB/IBP/BHT “可控训练”做扎实（3~5 天）

目标：回答“训练真的进入对应预测结构了吗？”。

任务：
1. BTB：index 冲突热图 + replacement 模型（已有 `exp_btb_index_v1` / `exp_btb_replacement_v1`）。
2. IBP：site/target/history 三维扫描（已有 `exp_ibp_history_v1`）。
3. BHT：新增“方向专用”实验，隔离 BTB 影响（固定 target，只扰动 taken pattern）。

通过标准：
- 每个结构至少有 1 套稳定冲突构造（可复现 >80% 轮次方向一致）。

---

## Phase C：RQ1 指令组合矩阵（核心阶段，5~7 天）

目标：列出“训练类型 × victim 类型”哪些在 C910 可触发 Phantom。

建议矩阵（先做 10 个高价值组合）：
- train: `jmp*`, `jmp`, `jcc`, `ret`, `non-branch`
- victim: `jmp*`, `jmp`, `jcc`, `ret`, `non-branch`

实验模板（每个 cell）：
1. 训练 A->C（构造预测状态）
2. prime 观测通道状态
3. 执行 victim B + barrier
4. probe(C) 看 IF/ID/EX 痕迹
5. 与 negative control（非冲突 A’）对比

产物：
- 一张 C910 版“Table 1”热图（IF/ID/EX 到达层级）。

---

## Phase D：RQ2 观测通道分层（并行推进，3~5 天）

目标：确定每种组合能到达流水线哪一层。

通道设计：
1. IF：I-cache Prime+Probe（已具备）
2. ID：优先尝试 PMU 事件；若不可得，设计“译码侧替代信号”（如前端带宽/冲突序列差分）
3. EX：D-cache 侧单 load 痕迹（短窗口下先做单 load，不做双 load gadget）

通过标准：
- 每个可触发组合至少判定到 IF 或更深；关键组合需给出层级证据链。

---

## Phase E：RQ3 原语化与最小 PoC（5~10 天）

目标：从“可触发”走到“可利用”。

优先原语：
1. P1（映射可执行页探测，IF 通道）
2. 若 EX 可见，再做 P2（映射不可执行页探测，D-cache 通道）
3. 最后评估寄存器值泄露类原语（P3，门槛最高）

PoC 目标（先小后大）：
- 用户态地址空间内最小泄露闭环 -> 再讨论跨特权扩展。

---

## 4. 为什么这个顺序是合理的

1. 先证实“结构有效”再做“漏洞触发”，避免空转。
2. 先做 index/replacement 逆向，再做组合矩阵，可显著提升成功率与统计显著性。
3. 先 IF 再 EX，符合 Phantom 的核心价值：即使不到 EX 也可能可利用。
4. 先最小原语再端到端攻击，减少调试维度。

---

## 5. 近期执行清单（你现在就能继续跑）

1. 固定当前 `0x17f`，补跑 BTB/IBP 多轮，产出稳定冲突集（用于后续矩阵）。
2. 新建 `train-victim-matrix` 实验骨架（统一接口 + 统一输出 schema）。
3. 先完成 3 个“代表性组合”：
   - `train=jmp* -> victim=non-branch`
   - `train=jmp  -> victim=jcc`
   - `train=non-branch -> victim=jmp*`
4. 每个组合至少给 IF 证据；若能给 EX 证据再升级。

---

## 6. 风险与对策

- 计时量化噪声（rdtime 粗粒度）  
  -> 提高样本、加轮次、用中位数和稳健统计。

- 结构耦合（BTB/BHT/IBP 相互干扰）  
  -> 单变量实验 + 严格对照组 + 负测试。

- “看不到”不等于“没有”  
  -> 分层观测（IF/ID/EX）避免误判。

---

## 7. 本轮新增复测记录

- 0x17f 快速复测（效率验证）：
  - `01_board_enablement/predictor_ablation/results/opensbi_bht_btb_ab_20260305/summary/baseline_on_recheck_20260305_metrics_summary.md`
- 0x17f Method-2 10轮复测（稳定性检查）：
  - `02_channels_and_primitives/results/method2_train_probe_20260305/summary/method2_on_rounds10_recheck_summary.md`

结论：Method-2 目前仍是“可用但不稳定”的辅助证据，后续需要通过更强冲突控制与更稳统计来提升可信度。
