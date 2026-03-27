# TH1520 / C910 BTB 用户态-内核态实验总结（2026-03-24）

## 1. 总结结论

### 1.1 用户态内部 BTB 冲突
- 结合 OpenC910 RTL、用户态微基准和 refined conflict test，外部可观测行为**更像 10-bit index**。
- 当前最符合实验的经验映射是：
  - `BTB index ≈ PC[12:3]`
- 不是仅靠 `PC[11:3]` 的 9-bit row 模型。

### 1.2 用户态是否可影响内核态 BTB / 目标预测
- 结论：**可以，且已经在板上观测到明显影响。**
- 单 victim same-process timing 测试中，`exact` 相比 `self` 的 probe 平均延迟提升稳定出现。
- single-victim `k=8, samples=2000, reps=20`：
  - `self = 1959.567 cycles/probe`
  - `control = 2031.914`
  - `row9 = 2008.918`
  - `exact = 2032.716`
  - `exact - self = +73.149` cycles/probe（20/20 为正）
  - `exact - row9 = +23.798` cycles/probe（13/20 为正）

### 1.3 Two-victim stronger test
- 新实现 dual-victim kernel probe：两个 kernel victim 满足
  - same `row9`
  - different `idx10`
  - same branch offset
  - same `low3`
- 板上 query 结果：
  - victim A: `pc=0xffffffff050d2010`, `idx10=0x002`, `row9=0x002`
  - victim B: `pc=0xffffffff050d3010`, `idx10=0x202`, `row9=0x002`
  - `delta = 0x1000`
- `k=8, samples=2000, reps=20` 结果：
  - victim A:
    - `self = 1888.438`
    - `control = 1916.598`
    - `exactB(peer) = 1959.995`
    - `exactA(self-exact) = 2024.858`
    - `exactA - exactB = +64.863`（20/20 为正）
  - victim B:
    - `self = 1891.092`
    - `control = 1908.240`
    - `exactA(peer) = 1978.207`
    - `exactB(self-exact) = 1983.101`
    - `exactB - exactA = +4.894`（12/20 为正）
- 结论：
  - dual-victim 结果对“**10-bit index**”提供了更强支持；
  - 尤其 victim A 上非常干净；
  - victim B 侧仍存在残余噪声/不对称。

## 2. broad perf vs timing

### 2.1 timing
- harness: `exp_btb_kernelprobe_inproc_time_v1.c`
- 测量方式：只用 `rdcycle` 包住一次 `ioctl(PROBE_ONCE)`
- 更接近“victim probe 本体”的外部耗时。

### 2.2 broad perf
- harness: `exp_btb_kernelprobe_inproc_perf_v1.c`
- 计数器：`cycles`, `r6(inst_branch_mispredict)`, `r7(inst_branch)`, `r27(ifu_stalled_cycle)`
- `exclude_user=1`，因此 attacker 本身不计数；但 kernel 的 `TRAIN_SELF`、`PROBE_ONCE`、syscall 路径都会计入。
- 它反映的是更宽的 kernel 前端活动窗口，因此噪声和混合效应更大。

## 3. self / control / row9 / exact 定义

### 3.1 self
- 只做 kernel victim 自训练，不插入用户态 attacker。

### 3.2 control
- 插入同样规模的用户态 direct-jump attacker，
- 但构造为：
  - 不同 `idx10`
  - 不同 `row9`
- 目的：提供“同样有用户跳转压力，但理论上不命中 victim BTB set”的基线。

### 3.3 row9 / peer-only
- 与 victim 共享低 9-bit row，但不共享完整 10-bit index。

### 3.4 exact
- 与 victim 共享完整 `PC[12:3]` 10-bit index。

## 4. 关键代码文件

### 4.1 保留的旧/当前文件
- `04_predictor_reverse_engineering/src/exp_btb_conflict_refine_v1.c`
- `04_predictor_reverse_engineering/src/exp_btb_kernelprobe_mode_v1.c`
- `04_predictor_reverse_engineering/src/exp_btb_kernelprobe_inproc_perf_v1.c`
- `04_predictor_reverse_engineering/src/exp_btb_kernelprobe_inproc_time_v1.c`
- `04_predictor_reverse_engineering/kernel/btb_kernel_probe/paper_btb_kernel_probe_main.c`
- `04_predictor_reverse_engineering/kernel/btb_kernel_probe/paper_btb_kernel_probe_asm.S`

### 4.2 新增的 dual-victim 文件
- `paper_btb_kernel_probe_dual.h`
- `04_predictor_reverse_engineering/kernel/btb_kernel_probe_dual/Makefile`
- `04_predictor_reverse_engineering/kernel/btb_kernel_probe_dual/paper_btb_kernel_probe_dual_main.c`
- `04_predictor_reverse_engineering/kernel/btb_kernel_probe_dual/paper_btb_kernel_probe_dual_asm.S`
- `04_predictor_reverse_engineering/src/exp_btb_kernelprobe_dual_time_v1.c`

## 5. 原始结果文件（本轮）
- `/tmp/kprobe_inproc_perf_k8.txt`
- `/tmp/kprobe_inproc_time_k8_20.txt`
- `/tmp/kprobe_dual_k2.txt`
- `/tmp/kprobe_dual_k4.txt`
- `/tmp/kprobe_dual_k8.txt`

## 6. 当前最稳妥的说法
- **用户态可以扰动内核态 BTB / target prediction 状态，这一点已经被板上实验支持。**
- **跨用户/内核场景下，行为仍更像 10-bit index 而不是纯 9-bit row。**
- dual-victim 设计增强了证据强度，但若要做“最终终证”，仍可继续降低 B 侧噪声并进一步纯化 probe 路径。
