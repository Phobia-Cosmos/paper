# grsecurity / experiments 下 SLS 相关实验复测（2026-03-15）

本目录保存对 `/home/undefined/Desktop/own/grsecurity/experiments` 中 **SLS/直线执行相关**实验的复测结果。

## 本次复测对象

### 1. `c910_article_kernel`

这个模块是当前最接近 **SLS / architecturally-dead fall-through load** 的实验：

- `victim_forward_jump`
- `victim_backward_jump`
- `victim_forward_jalr`
- `victim_backward_jalr`

这些 victim 都把一个 `ld t0, 0(a0)` 放在跳转后的**死路径**上，然后看这条死路径 load 是否会把目标 cache line 带热。

> 如果存在稳定的 straight-line style transient path，那么 `target` 应该比 `control` 更热。

### 2. `c910_btb_effect`

这是一个支持性基线实验，用来测试：

- 训练 victim 之后；
- 再用 same-PC / nop / unique-PC 干扰；
- victim 的整体时间是否变化。

它不是 SLS 本身，但可以帮助判断“BTB/训练效应是否明显到能直接体现在这个量级的总时间上”。

---

## 时间基准说明

### 之前那次复测

之前我复测 `c910_article_kernel` / `c910_btb_effect` 时，使用的是源码里原本的：

- `rdtime`

不是 `rdcycle`。

原因很直接：

- 原始源码的 kernel module 内联汇编就是 `rdtime %0`
- 我当时先按原始实验逻辑复跑了一遍，没有改计时基准

### 这次补做的 rdcycle 版本

按你的要求，我又专门做了 `rdcycle` 版本源码并上板复跑：

- `rdcycle_variants/article_branch_probe/article_branch_probe_main.c`
- `rdcycle_variants/btb_effect/btb_effect_main.c`

新增结果文件：

- `article_branch_probe_rdcycle_retest_20260315.log`
- `article_branch_probe_rdcycle_retest_20260315_summary.txt`
- `btb_effect_rdcycle_retest_20260315.log`

## 更正：上面这组 kernel-module rdcycle 结果不能当作 phantom 同款复测

后续已经确认，这一版把 `rdcycle` 直接放进 kernel module 里读，**并不等价于**我们在 phantom / spectre 里验证通过的：

- `perf_event_open`
- `mmap(perf user page)`
- `ioctl(enable)`
- 同一个用户进程里执行 `rdcycle`

因此上面那组“全 0”的 kernel-module `rdcycle` 结果，只能说明**实现路径不对**，不能直接作为最终结论。

真正纠正后的版本已经另行完成，见：

- `02_userspace_perf_mmap_rdcycle_sls_retest_20260315.md`
- `userspace_rdcycle_sls/`

---

## rdcycle 复测结论

### 1. article / SLS 主实验在 rdcycle 下不可用

rdcycle 版本复测后，出现了非常明确的问题：

- calibration:
  - `hot_mean=0.000`
  - `cold_mean=0.000`
- 正控：
  - `target_mean_ticks=0.000`
  - `control_mean_ticks=0.000`
  - `target_hit_rate=100%`
  - `control_hit_rate=100%`
- 所有 branch/jalr case：
  - 也全部是 `0.000`

也就是：

> kernel module 里这次读到的 `rdcycle` 结果根本不走字，整个实验退化成“所有访问都是 0 tick”。

### 2. btb_effect 在 rdcycle 下同样不可用

`btb_effect` 的 rdcycle 版本结果也是：

- `baseline total=0`
- `after_samepc total=0`
- `after_nop total=0`
- `after_unique total=0`

聚合仍然全 0。

### 3. 这说明什么

说明在**当前这块板子的当前内核环境**里：

> **kernel module 中直接执行 `rdcycle`，得到的是不可用结果。**

从现象看，更像是：

- `rdcycle` 在 kernel/s-mode 下没有正常递增；
- 或者相关计数在该上下文被 inhibit / gate 住了。

至少对这组 kernel SLS 实验来说，`rdcycle` 现在不能作为有效时间基准。

因此：

- 原始 `rdtime` 版本仍然是**唯一可工作的时间基准**
- `rdcycle` 版本我已经实际测试过，但结果是**不可用**

---

## 结果文件

### article / SLS 主实验

- 原始日志：
  - `article_branch_probe_retest_20260315.log`
- 汇总：
  - `article_branch_probe_retest_20260315_summary.txt`
- rdcycle 原始日志：
  - `article_branch_probe_rdcycle_retest_20260315.log`
- rdcycle 汇总：
  - `article_branch_probe_rdcycle_retest_20260315_summary.txt`
- 旧结果对照：
  - `article_probe_old_try2_summary.txt`

### BTB effect 基线

- 原始日志：
  - `btb_effect_retest_20260315.log`
- rdcycle 原始日志：
  - `btb_effect_rdcycle_retest_20260315.log`

---

## 本次结论

## 1. `c910_article_kernel` 复测结论

### 正控仍然有效

正控 `load A/B` 结果正常：

- `delta_mean_ticks ≈ +0.40`
- `delta_hit_rate ≈ +40%`

这说明：

- cache probe 方式本身是有效的；
- target / control 区分能力正常。

### 但 branch / jalr 死路径没有出现稳定正信号

本次 3 轮复测中：

- `forward direct jump (no flush-like)`  
  `delta_mean_ticks ≈ -0.0123`，`delta_hit_rate ≈ -1.22%`

- `forward direct jump (with flush-like)`  
  `delta_mean_ticks ≈ +0.0110`，`delta_hit_rate ≈ +1.35%`

- `backward direct jump (no flush-like)`  
  `delta_mean_ticks ≈ -0.0027`，`delta_hit_rate ≈ -0.27%`

- `backward direct jump (with flush-like)`  
  `delta_mean_ticks ≈ -0.0090`，`delta_hit_rate ≈ -0.20%`

- `forward jalr (no flush-like)`  
  `delta_mean_ticks ≈ -0.0067`，`delta_hit_rate ≈ -0.68%`

- `forward jalr (with flush-like)`  
  `delta_mean_ticks ≈ -0.0040`，`delta_hit_rate ≈ +0.32%`

- `backward jalr (no flush-like)`  
  `delta_mean_ticks ≈ -0.0027`，`delta_hit_rate ≈ -0.30%`

- `backward jalr (with flush-like)`  
  `delta_mean_ticks ≈ -0.0053`，`delta_hit_rate ≈ -0.63%`

这些数值都接近 0，且方向不稳定。

### 与旧结果对照

和旧的 `article_probe_kernel_try2.log` 相比，本次结论没有翻转，反而更明确：

- 正控一直强；
- branch / jalr 死路径信号一直接近 0；
- 说明这个实验**没有抓到稳定 SLS 痕迹**。

当前判断：

> 在这套 article-style kernel SLS probe 上，**当前板子上没有观察到稳定、可重复的 straight-line speculation 正信号**。

---

## 2. `c910_btb_effect` 复测结论

聚合结果：

- `aggregate_delta_same = 0`
- `aggregate_delta_nop = 0`
- `aggregate_delta_unique = 0`

也就是：

- same-PC 干扰没有带来可见差异；
- nop 干扰没有带来可见差异；
- unique-PC 干扰也没有带来可见差异。

当前判断：

> 这个量级下，BTB effect 没有在该实验的总时间指标中显现出来。

---

## 总结

本次对 grsecurity/experiments 下 SLS 相关实验的复测，结论是：

1. **article-style SLS kernel probe**
   - 正控有效；
   - 但 branch/jalr 死路径没有稳定正信号；
   - 目前不支持“该实验已证明 C910 上存在明显 SLS”。

2. **btb_effect**
   - 聚合差异为 0；
   - 说明至少在这个粗粒度总时间指标上，BTB 干扰效应没有显现。

因此，和我们当前 `paper/03_train_victim_matrix` 主线的结论是相容的：

> **C910 上并不是所有“看起来像 SLS/Phantom 的构造”都能直接打出明显信号。当前更值得继续追的是我们主线里已经缩到的候选点，例如 `indirect -> ret`，而不是继续沿用这套 article-style SLS kernel probe。**
