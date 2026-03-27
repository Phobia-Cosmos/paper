# 34. 用 `perf+mmap+rdcycle` 重新测试 Phantom 代码（2026-03-14）

## 1. 方法

我已经把 `02_channels_and_primitives/src/timer_backend.c` 改成：

- 当请求 `TIMER_RDCYCLE` 时，先执行：
  - `perf_event_open(PERF_COUNT_HW_CPU_CYCLES)`
  - `mmap(perf user page)`
  - `ioctl(RESET/ENABLE)`
- 然后再用 `rdcycle` 做真实计时

因此现在 Phantom 代码里所有基于 `timer_backend` 的实验，都可以通过同一套方式切到 `rdcycle`。

验证文件：

- `02_channels_and_primitives/results/exp_probe_capabilities_rdcycle_lab_riscv_20260314.txt`

现象：

- 原始 probe 仍会显示裸 `rdcycle` trap
- 但 timer backend 已经能选中 `rdcycle`

这与我们要的目标一致：

> 不要求“裸 `rdcycle` 可直接执行”，只要求实验进程在 `perf+mmap` 初始化后能稳定读取 cycle。

---

## 2. Method-2 训练/探测实验

结果文件：

- `02_channels_and_primitives/results/method2_train_probe_rdcycle_lab_riscv_20260314.txt`

结果：

- `control mean = 1052018.442`
- `attack  mean = 1050964.950`
- `delta(control-attack) = +1053.492 cycles`
- `ratio = 0.998999`

和早期 `rdtime` 版本相比，这个结果更容易解释成：

- attack 组略快；
- 训练 target 后，probe target 更热；
- 即 **method-2** 在 `rdcycle` 下仍然保持正向信号。

---

## 3. Train/Victim mirrored IF case 复测

我挑了之前最值得继续看的两个 case，用 `rdcycle` 重跑：

1. `train_conditional__victim_ret`
2. `train_direct__victim_indirect`

结果文件：

- `03_train_victim_matrix/results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_rdcycle_r8_20260314_train_conditional__victim_ret_summary.csv`
- `03_train_victim_matrix/results/pc_relative_mirror_if_20260313/summary/pc_relative_mirror_rdcycle_r8_20260314_train_direct__victim_indirect_summary.csv`

### 3.1 `train_conditional__victim_ret`

关键字段：

- `delta_median = +741.54`
- `delta_p50_avg = +409.625`
- `delta_p50_median = +403.5`
- `delta_p50_pos_rounds = 6`
- `delta_p50_neg_rounds = 2`

perf corroboration 也明显偏正：

- `cpu_cycles delta_median = +15589.79`
- `instructions delta_median = +3799.25`
- `branches delta_median = +504.67`

这个 case 相比之前 `rdtime` 下的弱信号，现在已经明显变强。

### 3.2 `train_direct__victim_indirect`

关键字段：

- `delta_median = -571.48`
- 但 `delta_p50_avg = +717.125`
- `delta_p50_median = +462.5`
- `delta_p50_pos_rounds = 6`
- `delta_p50_neg_rounds = 2`

perf corroboration：

- `cpu_cycles delta_median = +8556.125`
- `instructions delta_median = +1709.79`
- `branches delta_median = +373.33`

这个 case 的 mean/median 仍然被噪声和 outlier 影响，但 robust 统计（p50）与 perf 指标都偏正。

因此当前判断是：

- `train_direct__victim_indirect`：**仍是候选**，但还没像 `conditional -> ret` 那样干净。

---

## 4. 当前结论

`rdcycle` 打通以后，Phantom 这条线的结果比 `rdtime` 更有信息量：

1. `method-2` 继续保持正向。
2. `train_conditional__victim_ret` 从之前的弱候选，提升成了当前最值得追的点。
3. `train_direct__victim_indirect` 仍然值得保留，但需要继续做更稳健的 round 级过滤或负对照。

换句话说：

> `perf+mmap+rdcycle` 确实把我们之前被 `rdtime` 粒度压扁的一部分 Phantom 信号重新拉出来了。

