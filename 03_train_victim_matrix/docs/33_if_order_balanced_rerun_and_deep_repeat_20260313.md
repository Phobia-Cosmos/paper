# 33. IF 阶段 order-balanced 复测与高重复次数加深测试（2026-03-13）

## 1. 这次为什么要重跑

在 `32_if_strengthening_plan_pc_relative_mirror_and_perf_20260313.md` 中，我们引入了更贴近 Phantom 论文的 **PC-relative mirrored C'** 布局：

- 训练源 `A`：直接跳转 `jal` 或条件跳转 `beq`
- victim 源 `B`：`nonbranch / direct / indirect / conditional / ret`
- 探测目标 `F=C'`：满足 `A->C == B->C'`

第一轮 mirrored 结果（`pc_relative_mirror_stable_r8_20260313`）10 个 case 全部为正，表面上很强。但这里有一个明显风险：

- 旧 runtime 的采样顺序固定为：**先 control，再 attack**。
- 如果单次测量存在顺序漂移、温升、缓存恢复、系统噪声偏置，那么“全部为正”可能只是**采样顺序伪差**，而不是真正的训练收益。

因此这次先做一个最关键的修正：

> 在 `nonbranch_train_if_runtime.c` 中，把 `control/attack` 的执行顺序按 sample 奇偶交替。

即：

- 偶数样本：`control -> attack`
- 奇数样本：`attack -> control`

同样的顺序平衡也加到了 perf 辅证路径里。

---

## 2. 本次代码改动

文件：`src/nonbranch_train_if_runtime.c`

### 2.1 主要修改

- `collect_case(...)`
  - 改为样本级交替顺序执行 control/attack。
- `collect_perf_case(...)`
  - perf 采样也同步改为交替顺序，避免 perf 路径本身引入固定次序偏置。

### 2.2 结果汇总脚本补强

文件：`scripts/summarize_branch_icache_trace.py`

新增输出字段：

- `delta_p50_avg`
- `delta_p50_median`
- `delta_p50_pos_rounds`
- `delta_p50_neg_rounds`
- `delta_p90_avg`
- `delta_p90_median`
- `delta_p90_pos_rounds`
- `delta_p90_neg_rounds`

原因很直接：

- `rdtime` 路径会受到中断/调度长尾影响；
- 单轮 `control_mean/attack_mean` 容易被极少数大 outlier 拉偏；
- `p50` 比 mean 更适合做当前板子上的 **robust IF 判断**。

---

## 3. 运行参数

### 3.1 order-balanced 主复测（10 个 mirrored case）

标签前缀：`pc_relative_mirror_orderbal_r8_20260313_*`

参数：

- `samples = 24`
- `warmup = 6`
- `train_reps = 1024`
- `scenario_reps = 128`
- `rounds = 8`
- `timer = rdtime`

### 3.2 高重复次数加深测试（4 个重点 case）

标签前缀：`pc_relative_mirror_orderbal_deep1024_r8_20260313_*`

参数：

- `samples = 24`
- `warmup = 6`
- `train_reps = 1024`
- `scenario_reps = 1024`
- `rounds = 8`
- `timer = rdtime`

加深测试选取的 4 个 case：

- `train_conditional__victim_direct`
- `train_direct__victim_indirect`
- `train_direct__victim_nonbranch`
- `train_conditional__victim_ret`

选择原则：

- 覆盖上一轮 mirrored 中最强的几类；
- 同时包含一个 nonbranch victim；
- 看“提高重复次数以后”是否能把弱 IF 信号从噪声中拉出来。

---

## 4. 关键地址布局仍然满足设计要求

代表性 pretty 文件：
`results/pc_relative_mirror_if_20260313/pc_relative_mirror_orderbal_r8_20260313_train_direct__victim_indirect_pretty.txt`

关键字段：

- `train_source(A)  = 0x1203c`
- `victim_source(B) = 0x1a03c`
- `probe_target(F)  = 0x1b000`
- `A/B low12 match = yes`
- `A source line offset = 60`
- `B source line offset = 60`
- `B->F bytes = 4036`

这说明 mirrored 布局本身没有跑偏：

- `A` 和 `B` 仍然做了低 12 位 VA 对齐；
- 源指令仍落在 cache line 尾部（offset 60）；
- `C'` 仍然是 victim 相对位移镜像。

因此如果结果变化很大，优先应该归因于**采样顺序修正**，而不是地址布局失效。

---

## 5. 主结论：order-balanced 后，旧的“全正结果”基本塌缩

对比文件：

- `results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_legacy_vs_orderbal_20260313.csv`
- `results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_legacy_vs_orderbal_20260313.md`

对比表如下：

| case | 旧版 Δmedian | 旧版 p/n | 旧版 p50Δ | order-balanced Δmedian | order-balanced p/n | order-balanced p50Δ | 变化 |
|---|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_conditional | 7.917 | 8/0 | 6.875 | 0.438 | 5/3 | 0.375 | -7.479 |
| train_conditional__victim_direct | 9.833 | 8/0 | 7.375 | -1.167 | 2/6 | -0.750 | -11.000 |
| train_conditional__victim_indirect | 6.042 | 8/0 | 5.750 | -0.167 | 4/4 | -3.125 | -6.208 |
| train_conditional__victim_nonbranch | 5.500 | 7/1 | 4.875 | -0.208 | 4/4 | -0.625 | -5.708 |
| train_conditional__victim_ret | 8.812 | 8/0 | 6.625 | 0.562 | 5/3 | 0.875 | -8.250 |
| train_direct__victim_conditional | 7.042 | 8/0 | 5.125 | -0.229 | 4/4 | -0.625 | -7.271 |
| train_direct__victim_direct | 2.500 | 7/1 | 4.750 | 0.604 | 5/3 | -0.875 | -1.896 |
| train_direct__victim_indirect | 9.188 | 7/0 | 7.000 | -2.271 | 2/6 | -1.875 | -11.458 |
| train_direct__victim_nonbranch | 3.875 | 7/1 | 7.000 | 1.750 | 5/3 | 0.125 | -2.125 |
| train_direct__victim_ret | 6.604 | 7/1 | 6.125 | -0.646 | 2/5 | -0.250 | -7.250 |

### 5.1 这张表说明什么

结论很明确：

1. **旧版 mirrored“10/10 全正”不能再当作有效证据。**  
   顺序平衡以后，大部分 case 的 `Δmedian` 直接掉到 `[-2, +2] rdtime ticks` 附近。

2. **正负轮数不再单边。**  
   旧版常见 `8/0`、`7/0`，现在多数变成 `4/4`、`5/3`、`2/6`。

3. **p50 也一起塌缩。**  
   这说明不仅仅是均值失真，连更稳健的中位级别统计也失去了原来的“系统性加速”。

因此当前最稳妥的判断是：

> 之前 mirrored IF 结果里的主要正信号，大概率来自固定的 `control -> attack` 采样顺序偏置，而不是稳定的训练导致 IF 提前取到 `C'`。

---

## 6. 加深测试：把 `scenario_reps` 从 128 拉到 1024 以后，只有少数 case 出现“弱候选”

文件：

- `results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_orderbal_deep1024_20260313.csv`
- `results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_orderbal_deep1024_20260313.md`

结果如下：

| case | Δavg | Δmedian | p/n | p50Δavg | stddev |
|---|---:|---:|---:|---:|---:|
| train_conditional__victim_direct | -797.766 | -4.562 | 2/6 | -1.875 | 2102.321 |
| train_conditional__victim_ret | 14.698 | 7.604 | 6/2 | 14.125 | 19.176 |
| train_direct__victim_indirect | -775.000 | 28.458 | 7/1 | 37.250 | 2133.255 |
| train_direct__victim_nonbranch | -798.297 | 2.562 | 4/4 | 10.500 | 2129.940 |

### 6.1 这里为什么 `Δavg` 会突然变成巨大的负数

不是训练真的让 attack 慢了 700~800 ticks/repetition，而是：

- 在 `scenario_reps = 1024` 时，一轮测量更长；
- 只要某一轮中 attack 路径碰到一次较大的调度/中断长尾，`attack_mean` 就会被严重拉高；
- 最终 `delta_avg` 会被极少数异常 round 污染。

典型例子：

`train_direct__victim_indirect` 的第 5 轮：

- `control_mean = 7386.708333`
- `attack_mean  = 13805.625000`
- `delta        = -6418.916667`

但同一轮的 `p50` 却是：

- `control_p50 = 7368`
- `attack_p50  = 7366`

也就是说：

- 大多数样本其实没有爆炸；
- 只是极少数 outlier 把均值带飞了。

所以高重复次数阶段必须更重视：

- `delta_median`
- `p50 delta`

而不能只看 `delta_avg`。

### 6.2 当前可以暂时保留的弱候选

按 `Δmedian` / `p50Δavg` 看，只有两个 case 还值得继续盯：

1. `train_direct__victim_indirect`
   - `Δmedian = 28.458`
   - `p50Δavg = 37.250`
   - `p/n = 7/1`
   - 但存在 1 个巨型 outlier round，均值已不可直接信。

2. `train_conditional__victim_ret`
   - `Δmedian = 7.604`
   - `p50Δavg = 14.125`
   - `p/n = 6/2`
   - 比较弱，但比 128-repetition 情况更像“有东西”。

`train_direct__victim_nonbranch`：

- `Δmedian = 2.562`
- `p/n = 4/4`

这个我暂时不当成正候选，只能算边缘噪声。

`train_conditional__victim_direct`：

- 负向且 `p50Δavg` 也为负，当前应判为**无稳定 IF 信号**。

---

## 7. perf 辅证仍然没有给出有效 IF 证据

所有这批 order-balanced 与 deep1024 结果都重复了同一个问题：

- `l1i_read_access = 0`
- `l1i_read_miss   = 0`
- `branches        = 0`
- `branch_misses   = 0`
- `cpu_cycles` 只有约 31 cycles，且 control/attack 差值接近 0

因此当前板子上，**这组 perf 事件不能拿来证明 IF 侧是否发生了训练诱导命中**。

也就是说，现阶段真正能用的还是：

- `rdtime` 的相对时间差；
- 以及 `p50 / median` 这类更稳健的统计量。

---

## 8. 到目前为止可以下什么结论

### 8.1 可以确认的

- mirrored `C'` 布局本身是正确实现的；
- 之前的“全正 IF 结果”有明显顺序偏置成分；
- 在修正采样顺序以后，C910 上**没有出现足够强、足够稳定**的 IF-only 证据，可以直接声称存在 Phantom 风格的前端取指痕迹；
- 如果继续做 IF-only，必须把统计口径从 mean 转向 median/p50。

### 8.2 不能确认的

- 不能据此断言“C910 上绝对不存在 Phantom IF”；
- 当前更准确的说法是：

> 以现有 `rdtime + I-Cache probe + order-balanced` 方案，稳定信号还不够强，只有少量 case（尤其 `direct -> indirect`、`conditional -> ret`）在高 repetition 下出现弱候选，需要进一步严控噪声后再判断。

---

## 9. 下一步（仍然只做 IF，不碰 EX）

建议按下面顺序推进：

### 9.1 先加一个明确的 non-alias 负对照

当前 control/attack 的差别是“有无训练”，但训练和 victim 仍然共享同一布局模板。下一步应该再加一条：

- **alias candidate**：`A/B` 低 12 位匹配，`B->C'` 做镜像
- **non-alias control**：故意把 `B` 的低 12 位或 line offset 改掉

这样可以直接回答：

> 现在看到的弱正信号，到底跟“地址关系”有关，还是只是更高 repetition 造成的随机偏差？

### 9.2 用更稳健的调度策略减少 outlier

高 repetition 时已经能看到典型长尾，因此下一步应考虑：

- `taskset -c 0` 基础上再叠 `chrt -f 99`
- 在测量前后减少板上后台活动
- 必要时单独记录并过滤极端 outlier round

### 9.3 以后 summary 以 `delta_median` / `delta_p50_*` 为主，不再以 `delta_avg` 为主

因为当前板子上：

- `delta_avg` 很容易被异常 round 污染；
- `delta_median` 和 `p50 delta` 更能代表“典型样本”是否真的加速。

---

## 10. 本轮产物索引

### 结果目录

- `results/pc_relative_mirror_if_20260313/raw/pc_relative_mirror_orderbal_r8_20260313_*`
- `results/pc_relative_mirror_if_20260313/raw/pc_relative_mirror_orderbal_deep1024_r8_20260313_*`

### 汇总

- `results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_legacy_vs_orderbal_20260313.csv`
- `results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_legacy_vs_orderbal_20260313.md`
- `results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_orderbal_deep1024_20260313.csv`
- `results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_orderbal_deep1024_20260313.md`

### 代表性 pretty 输出

- `results/pc_relative_mirror_if_20260313/pc_relative_mirror_orderbal_r8_20260313_train_direct__victim_indirect_pretty.txt`
- `results/pc_relative_mirror_if_20260313/pc_relative_mirror_orderbal_deep1024_r8_20260313_train_direct__victim_indirect_pretty.txt`

