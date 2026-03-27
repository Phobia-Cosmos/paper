# C910 预测结构逆向：详细实验规划（BTB/BHT/IBP/RAS）

Date: 2026-03-05

## 1. 先做哪个：BHT 还是 BTB？

建议顺序：**BTB -> IBP -> BHT -> RAS**。

原因：
1. 你的当前目标（Phantom/branch source 错配）首先依赖“目标预测”链路，BTB/IBP优先级更高。
2. BTB 的可控 PC 实验更直接、信号一般更强，适合先把测量体系跑稳。
3. BHT 容易被 BTB 命中/缺失影响；先掌握 BTB 冲突关系，再做 BHT 更容易隔离变量。

---

## 2. 我们在“架构层”如何研究“微架构结构”

核心思想：**不能直接读预测器状态，只能通过副作用反推**。

可用观测通道（按优先级）：
1. `timing`：受害分支/路径耗时（最通用）。
2. `I-cache footprint`：探测 target 或 fall-through 是否被预取/取指。
3. `perf_event`（若可用）：`branch-misses`、`inst_branch_mispredict`、`indirect branch mispredict`。
4. `D-cache footprint`：若误预测路径走到 EX，可见执行痕迹。

判定原则：
- 至少 3 轮独立重复；
- 使用中位数 + 分位数（p50/p90/p99）；
- 对照组完整（无训练、非冲突地址、随机地址）。

---

## 3. 结构级分析方法

## 3.1 BTB（目标预测）

### 要回答的问题
1. index 用哪些 PC 位？
2. set/way 规模与容量拐点？
3. replacement 是 FIFO/LRU/PLRU 哪类？
4. tag 包含哪些位（高位、上下文信息）？

### 实验路径

**BTB-E1 容量扫描**
- 固定 victim PC，增加 attacker 数量 K。
- 看 victim probe 延迟曲线拐点。

**BTB-E2 冲突热图/索引位反推**
- 固定 victim，扫大量 attacker PC。
- 统计 `delta(attacker->victim)`，做 `idx_delta mod P` 扫描。
- 再做单比特翻转（每次仅改一个 PC 位）定位敏感位。

**BTB-E3 替换策略**
- 从冲突集中选 A/B/C 同组候选。
- 运行 `A,B,probeA` / `A,B,C,probeA` / `A,B,A,C,probeB`。
- 比较被驱逐概率拟合替换模型。

**BTB-E4 tag 与上下文**
- 固定 index 位，改高位看是否 alias。
- 跨进程/跨 ASID 对照，验证是否有上下文隔离标签。

### 命中观测
- 最直接：victim 分支路径耗时下降。
- 前端证据：victim target I-cache 命中率上升。
- PMU证据（若支持）：branch miss 降低。

---

## 3.2 IBP（间接目标预测）

### 要回答的问题
1. 单 call-site 的可记忆目标数（容量/混叠）？
2. 索引是否混入 history/path？
3. 不同 call-site 是否共享 set（跨 site 污染）？

### 实验路径

**IBP-E1 单 site 多目标容量**
- 固定一个 `jalr` call-site。
- 训练目标集合大小从 1 增加到 N，测 victim target probe。

**IBP-E2 history 参与性**
- 保持 site/target 不变，切换 history 模式（always/alt/random）。
- 看冲突热图是否迁移。

**IBP-E3 site 扫描**
- 固定 victim site，扫 attacker site。
- 找 site 级 alias 结构。

**IBP-E4 组合模型**
- 二维扫描 `(site_i, target_j)`，在固定 history 下建冲突矩阵。

### 命中观测
- `jalr` 路径耗时变化；
- I-cache 上被预测 target 的热化；
- PMU 的 indirect mispredict（若可用）。

---

## 3.3 BHT（方向预测）

### 要回答的问题
1. 方向索引如何由 PC/history 组合？
2. history 长度大致多少？
3. chooser/selector 是否独立索引（bi-mode 选择器）？

### 实验路径

**BHT-E1 方向信号基线**
- 单条件分支：always-taken / always-NT / alternating / random。
- 建立 mispredict penalty 基准。

**BHT-E2 history 长度估计**
- 使用可控训练串，逐步增加模式长度 L。
- 当预测收益不再增加时估计有效 history 深度。

**BHT-E3 PC位影响与冲突**
- 固定 history，改 branch PC 位（函数对齐 + stub 间距）。
- 观察哪些位变化导致共享/冲突。

**BHT-E4 BHT 与 BTB 解耦**
- 用短跳/近邻布局保证 BTB 常命中，重点看方向变化；
- 或用 I-cache marker 分别放在 taken/fall-through，观察哪条被前端取指。

### 命中观测
- 方向预测正确时，分支链整体耗时下降；
- taken/fall-through 对应 marker 的 I-cache 热度差；
- PMU branch-miss 变化。

---

## 3.4 RAS（返回地址栈）

### 要回答的问题
1. 深度边界（是否 12）在你板子上是否稳定出现？
2. overflow/underflow 后恢复行为如何？

### 实验路径

**RAS-E1 深度扫描**
- 构造 1..N 层真实 call/ret。
- 看每次 ret 平均延迟在阈值附近是否抬升。

**RAS-E2 污染/恢复**
- 插入异常 call/ret 序列，再测试正常函数返回。

### 命中观测
- return 路径耗时与误预测率。

---

## 4. 逐步执行总路线（按周/阶段）

### Phase A：测量系统固化
1. 固核、固定频率策略、统一统计格式。
2. 先验证 `timer_backend` 与 `perf_event`可用性。

### Phase B：BTB 逆向
1. 跑 `exp_btb_index_v1` 多轮收敛冲突集。
2. 跑 `exp_btb_replacement_v1` 判替换模型。
3. 产出 `BTB index 假设 v1`。

### Phase C：IBP 逆向
1. 跑 `exp_ibp_history_v1` target/site/history 三维扫描。
2. 产出 `IBP index 受 history 影响的证据`。

### Phase D：BHT 逆向
1. 新增条件分支专用基准（解耦 BTB）。
2. 做 history 长度 + PC 位影响扫描。

### Phase E：跨结构联动（Phantom）
1. 将 BTB/IBP/BHT 逆向结果用于构造高成功率训练/冲突地址。
2. 用 I-cache marker 验证 decode 前后短窗口痕迹。

---

## 5. 当前仓库中可直接用的工具

- BTB 扫描：`04_predictor_reverse_engineering/src/exp_btb_index_v1.c`
- BTB 替换：`04_predictor_reverse_engineering/src/exp_btb_replacement_v1.c`
- IBP 扫描：`04_predictor_reverse_engineering/src/exp_ibp_history_v1.c`
- 一键运行：
  - `04_predictor_reverse_engineering/scripts/run_btb_round_v1.sh`
  - `04_predictor_reverse_engineering/scripts/run_ibp_round_v1.sh`
- 结果分析：`04_predictor_reverse_engineering/scripts/analyze_conflicts.py`

---

## 6. 风险与注意事项

1. `rdtime` 粒度有限，必须加大样本与重复轮数。
2. 不要只看单次 top 峰值，必须看跨轮稳定 residue。
3. 预测结构彼此耦合，设计实验时必须明确“主变量与控制变量”。
4. 开源 RTL 可作为先验，但板级结论必须由上板数据确认。

