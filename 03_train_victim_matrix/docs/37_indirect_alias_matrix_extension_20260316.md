# 37. indirect alias 子矩阵扩展到 5 个 victim（2026-03-16）

## 1. 这次改了什么

我没有继续扩大 coarse `full_if_matrix`，而是把当前**最有信息量的方法**并入 matrix 路线：

- 固定训练语义为 **indirect `jalr`**
- 保留三臂对照：
  - `control`
  - `negative`：`A- -> C`，`low12(A-) != low12(B)`
  - `positive`：`A+ -> C`，`low12(A+) == low12(B)`

原来的 `exp_indirect_alias_followup_if.c` 只覆盖：

- `victim_nonbranch`
- `victim_conditional`
- `victim_ret`

现在补成了一个完整的 5-victim 子矩阵，新增：

- `victim_direct`
- `victim_indirect`

新增文件改动位置：

- `src/exp_indirect_alias_followup_if.c`

没有新增新二进制，还是沿用原 runner：

- `scripts/run_indirect_alias_followup_case.sh`

---

## 2. 为什么这是比继续跑 coarse matrix 更值得做的改动

`full_if_matrix` 的控制组仍然是：

- **no training**

它适合粗筛，但不够回答下面这个问题：

> 到底是“只要训练就会变”，还是“训练源地址关系对上以后才会变”？

而 `indirect alias follow-up` 这条线能控制住：

1. 训练指令类型相同（都是 `jalr`）
2. target 相同（都是同一个 `C`）
3. source line offset 相同（都在 offset 60）
4. 唯一刻意变化的是：
   - `low12(A+) == low12(B)`
   - `low12(A-) != low12(B)`

因此它更像一个**强负对照矩阵**，比继续堆更多 no-training case 更有解释力。

---

## 3. 本次上板参数

开发板：

- `lab-riscv`

统一参数：

- timer backend: `rdcycle`
- samples: `48`
- warmup: `8`
- train reps: `2048`
- scenario reps: `256`

轮次：

- 5 个 case 都先跑 `8` 轮
- 新增的两个 case 再补到 `16` 轮：
  - `indirect_alias__victim_direct`
  - `indirect_alias__victim_indirect`

结果目录：

- `results/indirect_alias_followup_if_20260315/`

---

## 4. 8 轮首轮结果

| case | pos_adv_vs_neg_mean_avg | pos_adv_vs_neg_mean_median | pos_adv_vs_ctrl_mean_avg | 结论 |
|---|---:|---:|---:|---|
| `indirect_alias__victim_conditional` | `+407.50` | `+2.42` | `+280.63` | 很弱，接近噪声 |
| `indirect_alias__victim_direct` | `-109.61` | `-11.33` | `+516.92` | 混合 |
| `indirect_alias__victim_indirect` | `+533.12` | `+1153.09` | `+991.59` | 首轮最像正向 |
| `indirect_alias__victim_nonbranch` | `-1168.51` | `-1150.30` | `-1229.38` | 不支持 |
| `indirect_alias__victim_ret` | `-413.12` | `-498.73` | `-129.99` | 本轮不支持 |

首轮观察：

- 新增的 `victim_indirect` 看起来最有戏；
- 新增的 `victim_direct` 混合；
- 旧的 `ret` / `nonbranch` 在这次新布局下没有维持之前的正向。

---

## 5. 对新增两个 case 做 16 轮复验

### 5.1 `indirect_alias__victim_direct`

- `pos_adv_vs_neg_mean_avg = +500.42`
- `pos_adv_vs_neg_mean_median = +866.27`
- `pos_adv_vs_neg_pos_rounds = 10 / 16`
- `pos_adv_vs_ctrl_mean_avg = +174.88`
- `pos_adv_vs_ctrl_mean_median = +966.52`
- `pos_adv_vs_ctrl_pos_rounds = 10 / 16`
- `pos_adv_vs_neg_p50_median = +1273.0`
- `pos_adv_vs_ctrl_p50_median = +1062.5`

判断：

> `victim_direct` 从 8 轮的混合态，变成了一个**可保留的弱正向候选**。

### 5.2 `indirect_alias__victim_indirect`

- `pos_adv_vs_neg_mean_avg = -229.60`
- `pos_adv_vs_neg_mean_median = -127.92`
- `pos_adv_vs_neg_pos_rounds = 6 / 16`
- `pos_adv_vs_ctrl_mean_avg = -642.27`
- `pos_adv_vs_ctrl_mean_median = -846.90`
- `pos_adv_vs_ctrl_pos_rounds = 7 / 16`
- `pos_adv_vs_neg_p50_median = +20.5`
- `pos_adv_vs_ctrl_p50_median = -800.0`

判断：

> `victim_indirect` 的 8 轮首轮正向没有稳住。  
> 16 轮后整体回到不支持状态。

---

## 6. 这次结果最重要的含义

### 6.1 有帮助

这个改动确实有帮助，因为它把 indirect-training 方向从“3 个 follow-up case”提升成了“5-victim 子矩阵”，能更系统地回答：

> 哪些 victim 类型值得继续围绕 indirect training 深挖？

### 6.2 也暴露了一个事实

这次把新 victim 插入布局以后，旧 case 的结果也发生了变化。  
这说明：

> 当前 C910 上的 IF 侧信号，对**精确布局**仍然非常敏感。

这进一步支持一个结论：

- 后续不能只看“指令类型组合”
- 还必须固定和打印：
  - source offset
  - `low12`
  - `B->C`
  - probe 几何
  - 甚至 case 在整体 `.text` 中的相对布局

---

## 7. 当前建议

### 保留

- `indirect_alias__victim_direct`
  - 现在可作为**弱正向候选**

### 暂时降级

- `indirect_alias__victim_indirect`
  - 首轮正向没有稳住

### 结论层面

这次扩展后的 5-victim 子矩阵说明：

> indirect-training 路线仍然值得继续做，但要使用**固定布局、强负对照、分批重复**的方式继续推进。  
> 目前最值得继续保留的新点是 `indirect_alias__victim_direct`，而不是首轮看起来更强的 `victim_indirect`。
