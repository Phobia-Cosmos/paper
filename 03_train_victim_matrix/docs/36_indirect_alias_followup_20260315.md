# 36. indirect-training alias-control follow-up（2026-03-15）

## 1. 为什么要做这个 follow-up

`full_if_matrix` 的控制组是 **no training**。  
它适合做首轮筛选，但不够回答下面这个更关键的问题：

> 看到的提速，到底是“只要训练就会变”，还是“训练源地址和 victim 地址关系对上以后才会变”？

所以我补了一个更严格的 follow-up：

- 训练语义固定为 **indirect `jalr`**
- probe target 固定为 **同一个 C**
- victim 固定为某一类 `B`
- 比较三组：
  - `control`：不训练
  - `negative`：`A- -> C`，但 `low12(A-) != low12(B)`
  - `positive`：`A+ -> C`，且 `low12(A+) == low12(B)`

并且：

- `A+` / `A-` 都是 `jalr`
- `A+` / `A-` 的 source line offset 都是 `60`
- target 都是同一个 `C`

因此这个实验比 full matrix 更接近：

> 只看“训练源地址关系”这一项是否重要。

---

## 2. 新增代码

### 2.1 实验程序

- `src/exp_indirect_alias_followup_if.c`

### 2.2 运行脚本

- `scripts/run_indirect_alias_followup_case.sh`

### 2.3 汇总脚本

- `scripts/summarize_indirect_alias_followup.py`

结果目录：

- `results/indirect_alias_followup_if_20260315/`

---

## 3. 本次实际跑了什么

### 3.1 indirect alias follow-up（8 轮）

- `indirect_alias__victim_conditional`
- `indirect_alias__victim_ret`
- `indirect_alias__victim_nonbranch`

### 3.2 对更强候选再加轮数

又补跑了 16 轮：

- `indirect_alias__victim_ret`
- `indirect_alias__victim_nonbranch`

### 3.3 mirrored 候选复验

额外把之前唯一还保留的 mirrored 候选补到 16 轮：

- `train_conditional__victim_indirect`

---

## 4. 关键结果

## 4.1 `indirect_alias__victim_ret`

### 8 轮

- `pos_adv_vs_neg_mean_avg = +609.29`
- `pos_adv_vs_neg_pos_rounds = 6 / 8`
- `pos_adv_vs_ctrl_mean_avg = +1105.89`
- `pos_adv_vs_ctrl_pos_rounds = 6 / 8`

### 16 轮

- `pos_adv_vs_neg_mean_avg = +872.06`
- `pos_adv_vs_neg_mean_median = +966.25`
- `pos_adv_vs_neg_pos_rounds = 10 / 16`
- `pos_adv_vs_ctrl_mean_avg = +982.93`
- `pos_adv_vs_ctrl_mean_median = +1002.32`
- `pos_adv_vs_ctrl_pos_rounds = 10 / 16`

判断：

> 这是目前最稳的 indirect-training follow-up 点。  
> `A+` 相比 `A-` 与 control 都更容易让 probe 变快，说明“训练源地址关系”本身很可能在起作用。

---

## 4.2 `indirect_alias__victim_nonbranch`

### 8 轮

- `pos_adv_vs_neg_mean_avg = +1669.79`
- `pos_adv_vs_neg_pos_rounds = 7 / 8`
- `pos_adv_vs_ctrl_mean_avg = +503.85`
- `pos_adv_vs_ctrl_pos_rounds = 5 / 8`

### 16 轮

- `pos_adv_vs_neg_mean_avg = -336.25`
- `pos_adv_vs_neg_mean_median = +159.57`
- `pos_adv_vs_neg_pos_rounds = 9 / 16`
- `pos_adv_vs_ctrl_mean_avg = +307.46`
- `pos_adv_vs_ctrl_mean_median = +522.46`
- `pos_adv_vs_ctrl_pos_rounds = 9 / 16`

判断：

> 这个点有信号，但不够稳。  
> 16 轮后 mean 被噪声和 outlier 拉低，不过中位数仍然偏正，暂时保留为弱候选。

---

## 4.3 `indirect_alias__victim_conditional`

### 8 轮

- `pos_adv_vs_neg_mean_avg = -413.75`
- `pos_adv_vs_neg_pos_rounds = 4 / 8`
- `pos_adv_vs_ctrl_mean_avg = +388.74`
- `pos_adv_vs_ctrl_pos_rounds = 5 / 8`

判断：

> positive 相比 negative 没有稳定优势。  
> 这个 case 当前不支持继续投入。

---

## 4.4 `train_conditional__victim_indirect`（mirrored `C'`，16 轮）

- `delta_mean = +44.56`
- `delta_median = +615.23`
- `delta_trimmed_mean = +342.23`
- `delta_pos_rounds = 10 / 16`
- `delta_neg_rounds = 6 / 16`

判断：

> 它没有翻成明显负向，但也没有足够强。  
> 目前仍只能算弱候选，不足以当作主线突破口。

---

## 5. 到这里怎么理解

本次 follow-up 最重要的收获，不是“所有 indirect case 都成立”，而是：

1. **indirect -> ret** 在 alias-control 设计下仍然能站住；
2. 这说明我们在 full matrix 里看到的那批 `indirect training` 信号，并不只是“训练了就热”这么简单；
3. 至少对 `victim_ret`，训练源地址关系本身是值得继续追的。

换句话说：

> `indirect training` 这条线没有被 follow-up 推翻，反而被收缩到了一个更像真的点：`indirect -> ret`。

---

## 6. 当前阶段结论

### 可以保留的点

1. **主候选**
   - `indirect_alias__victim_ret`

2. **弱候选**
   - `indirect_alias__victim_nonbranch`
   - `train_conditional__victim_indirect`

### 先降级的点

- `indirect_alias__victim_conditional`
- 之前的：
  - `train_conditional__victim_ret`
  - `train_direct__victim_indirect`

---

## 7. 下一步建议

接下来我建议只做两件事：

### A. 围绕 `indirect -> ret` 继续加强

可以继续补：

- 更大样本数；
- 更多 batch；
- probe block 长度变化；
- 关闭/打开一些前端 helper 后再测；
- 如果能做更严格负对照，再加一组。

### B. 开始设计 ID 通道

因为 IF 侧已经出现“有点像、但总是不够硬”的情况。  
如果 C910 上真的存在 decoder-detectable misprediction，那么：

- IF 侧可能有信号；
- 但 **ID 侧** 可能更能把“prefetch”和“真正进入前端流水”区分开。

所以再往下，最值得开始投入的不是继续铺更大矩阵，而是：

> 基于当前 `indirect -> ret` 主候选，开始想办法做 **decode-level** 观测。
