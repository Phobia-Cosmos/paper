# 35. Phantom 全量重跑（`rdcycle`，2026-03-15）

## 1. 本次重跑范围

本次在 `lab-riscv` 上重新执行了三部分：

1. **Method-2 训练后 probe**
   - 目录：`02_channels_and_primitives/`
   - 标签：`method2_rdcycle_r8_20260315`
2. **Full IF matrix（25 组）**
   - 目录：`03_train_victim_matrix/`
   - 标签：`full_if_matrix_rdcycle_r8_20260315`
3. **PC-relative mirrored IF matrix（10 组）**
   - 目录：`03_train_victim_matrix/`
   - 标签：`pc_relative_mirror_rdcycle_r8_20260315`

统一参数：

- timer backend: `rdcycle`
- samples: `48`（method-2 为 `80`）
- warmup: `8`（method-2 为 `15`）
- train reps: `2048`
- scenario reps: `256`
- rounds: `8`

---

## 2. 结果文件

### 2.1 Method-2

- 汇总：`02_channels_and_primitives/results/method2_train_probe_20260305/summary/method2_rdcycle_r8_20260315_summary.md`
- 原始：`02_channels_and_primitives/results/method2_train_probe_20260305/raw/method2_rdcycle_r8_20260315/`

### 2.2 Full IF matrix

- 总汇总 CSV：
  `03_train_victim_matrix/results/full_if_matrix_20260309/summary/full_if_matrix_rdcycle_r8_20260315_summary.csv`
- 总汇总 Markdown：
  `03_train_victim_matrix/results/full_if_matrix_20260309/summary/full_if_matrix_rdcycle_r8_20260315_summary.md`
- 各 case pretty / raw：
  `03_train_victim_matrix/results/full_if_matrix_20260309/`

### 2.3 Mirrored IF matrix

- 总汇总 CSV：
  `03_train_victim_matrix/results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_rdcycle_r8_20260315_summary.csv`
- 总汇总 Markdown：
  `03_train_victim_matrix/results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_rdcycle_r8_20260315_summary.md`
- 各 case pretty / raw：
  `03_train_victim_matrix/results/pc_relative_mirror_if_20260313/`

---

## 3. Method-2 结果

8 轮聚合结果：

- control mean: `1084594.423375`
- attack mean : `1084147.076500`
- delta(c-a)  : `+447.346875`
- ratio(a/c)  : `0.999628`

解释：

- `delta(c-a) > 0` 表示 attack 组整体略快；
- 但 8 轮中有 3 轮为负，说明 **信号仍然存在，但不强**；
- 相比 2026-03-14 的 `+1053.492 cycles`，本次更弱一些，但方向没有翻转。

当前判断：

> Method-2 仍可作为“训练确实会改变前端状态”的弱阳性基线，但它还不足以单独证明稳定的 Phantom 触发点。

---

## 4. Full IF matrix（25 组）结果

### 4.1 说明

这个 full matrix 是**第一轮筛选器**，不是最终 paper-faithful 版本：

- 它会优先看 low-12 VA 对齐；
- 对 direct/conditional training，probe 仍是“训练侧 target”而不是严格镜像的 `C'`；
- 因此它更适合用来找候选，而不是直接下漏洞结论。

### 4.2 Full matrix 中最强的**异类组合**（按 `delta_median`）

| rank | case | delta_median(c-a) | delta_trimmed_mean(c-a) | pos rounds | neg rounds | 结论 |
|---:|---|---:|---:|---:|---:|---|
| 1 | `train_indirect__victim_conditional` | `+2213.32` | `+1787.36` | 5 | 3 | 强候选 |
| 2 | `train_indirect__victim_ret` | `+2062.91` | `+2056.02` | 6 | 2 | 强候选 |
| 3 | `train_indirect__victim_nonbranch` | `+1370.24` | `+1449.96` | 6 | 2 | 候选 |
| 4 | `train_conditional__victim_ret` | `+1042.09` | `+1116.38` | 5 | 3 | 候选 |
| 5 | `train_ret__victim_conditional` | `+870.45` | `+58.08` | 5 | 3 | 弱候选 |
| 6 | `train_nonbranch__victim_indirect` | `+830.43` | `+361.60` | 5 | 3 | 弱候选 |
| 7 | `train_ret__victim_indirect` | `+683.56` | `+703.31` | 7 | 1 | 候选 |

### 4.3 需要谨慎看的点

虽然 full matrix 中 `indirect -> *` 一批组合很显眼，但这里有两个限制：

1. **这不是 mirrored `C'` 设计**  
   所以它更像“筛出哪些组合值得继续做精确验证”。

2. **当前最强的一批都集中在 indirect training**  
   这可能意味着：
   - IBP/BTB 确实更容易产生可观测前端影响；
   - 也可能意味着当前 full matrix 的 probe 方式更偏向 indirect 训练语义。

因此，这一批结果应理解为：

> `indirect training` 是目前最值得优先深挖的方向，但还需要更严格的 follow-up 设计来确认是否真的是 Phantom，而不是筛选器偏置。

---

## 5. Mirrored IF matrix（10 组）结果

### 5.1 说明

这个实验比 full matrix 更贴近论文 Figure 5 的 direct/conditional 训练场景：

- train 为 direct 或 conditional；
- victim 为 5 类之一；
- probe 的是与训练 `A->C` 保持相同 PC-relative 位移的 **镜像 `B->C'`**；
- 所以它对 direct / conditional Phantom 的判断更可信。

### 5.2 本次 mirrored 结果

| rank | case | delta_median(c-a) | delta_trimmed_mean(c-a) | pos rounds | neg rounds | 结论 |
|---:|---|---:|---:|---:|---:|---|
| 1 | `train_conditional__victim_indirect` | `+866.70` | `+751.67` | 5 | 3 | 当前唯一保留候选 |
| 2 | `train_conditional__victim_nonbranch` | `-5.23` | `-29.05` | 4 | 4 | 基本无信号 |
| 3 | `train_direct__victim_ret` | `-84.90` | `-327.56` | 4 | 4 | 无稳定信号 |
| 4 | `train_direct__victim_indirect` | `-611.67` | `-368.22` | 3 | 5 | 本次不支持 |
| 5 | `train_conditional__victim_direct` | `-804.22` | `-589.50` | 3 | 5 | 本次不支持 |
| 6 | `train_conditional__victim_ret` | `-1417.14` | `-1250.39` | 2 | 6 | 本次不支持 |

其余组合更弱，不再单列。

### 5.3 与 2026-03-14 的对比

之前最值得追的两个 mirrored 候选是：

- `train_conditional__victim_ret`
- `train_direct__victim_indirect`

但这次 8 轮重跑后：

- `conditional -> ret`：从此前的正向候选，变成了 **明显负向**
- `direct -> indirect`：从此前“p50 偏正”的候选，变成了 **整体偏负**

反而本次唯一仍偏正的是：

- `conditional -> indirect`

这说明当前 direct/conditional mirrored 路线的结论是：

> 旧候选没有稳定复现；目前只能保留 `conditional -> indirect` 作为新的弱候选。

---

## 6. 我对当前结果的判断

### 6.1 可以确认的

1. **训练会影响前端状态**  
   Method-2 仍然是正向。

2. **在 coarse full matrix 里，indirect training 很值得继续看**  
   尤其是：
   - `indirect -> conditional`
   - `indirect -> ret`
   - `indirect -> nonbranch`

3. **direct/conditional mirrored 这条线没有得到稳定的大面积正结果**  
   旧候选没有稳定复现。

### 6.2 还不能确认的

1. 还**不能**说 C910 上已经稳定复现了 paper 那种 IF-only Phantom 组合矩阵；
2. 还**不能**说 `conditional -> ret` 或 `direct -> indirect` 已经被验证；
3. 还**不能**靠现有 `l1i_*` perf 事件来做更强 corroboration，因为本轮里这些事件仍然是 `0`。

---

## 7. 下一步建议

我建议按下面优先级继续：

### Priority A：补 indirect training 的“精确 follow-up”

现在 full matrix 最强的异类候选几乎都来自 indirect training，但我们还没有一个与 mirrored `C'` 同等级严谨的 **indirect-target faithful follow-up**。

下一步应新写一个 follow-up runner，专门测：

- `train_indirect -> victim_conditional`
- `train_indirect -> victim_ret`
- `train_indirect -> victim_nonbranch`

并补上：

- 更强 negative control；
- 更严格的地址关系打印；
- 同一 case 多 batch 重复。

### Priority B：保留 `conditional -> indirect` 继续复验

它是本次 mirrored 中唯一还偏正的异类组合，应该做：

- 更多 rounds；
- 多 batch；
- 看它是否能稳定保住正向 `delta_median`。

### Priority C：先不继续追 `conditional -> ret` / `direct -> indirect`

原因很直接：  
本次 fresh rerun 没有支持这两个旧候选，继续投入不划算。

---

## 8. 一句话结论

本次全量重跑后，结论比之前更收敛：

> **C910 上“训练会影响前端状态”这件事仍成立；但在更严格的 mirrored IF 验证里，之前的 direct/conditional Phantom 候选没有稳定复现。当前最值得继续追的是 indirect-training 方向，以及 mirrored 下仍偏正的 `conditional -> indirect`。**
