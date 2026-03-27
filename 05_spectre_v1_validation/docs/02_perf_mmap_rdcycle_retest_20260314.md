# 02. 用 `perf_event_open + mmap(perf user page) + rdcycle` 重新测试 Spectre（2026-03-14）

## 1. 采用的方法

这次不再用裸 `rdcycle`，而是采用 `grsecurity/experiments/rdcycle_debug` 里已经验证过的方法：

1. `perf_event_open(PERF_COUNT_HW_CPU_CYCLES)`
2. `mmap()` perf user page
3. `ioctl(PERF_EVENT_IOC_RESET)`
4. `ioctl(PERF_EVENT_IOC_ENABLE)`
5. 然后在同一进程中执行 `rdcycle`

当前 `lab-riscv` 实测：

- 裸 `rdcycle`：仍然 trap
- 但 `perf+mmap` 之后，`rdcycle` 可以读到变化值

对应本地结果：

- `02_channels_and_primitives/results/exp_probe_capabilities_rdcycle_lab_riscv_20260314.txt`

其中最关键的一行是：

- `timer     : selected backend=rdcycle`

这说明我们本地 Phantom 框架里的 timer backend 已经成功接入该方法。

---

## 2. SP 参考仓库重新测试结果

参考目录：

- `/home/debian/Desktop/Mine-security-riscv-main`

### 2.1 Flush+Reload 基线

先把 `flush_reload_histogram/hist.c` 切到 `perf+mmap+rdcycle`。

结果文件：

- `05_spectre_v1_validation/results/sp_flush_reload_hist_rdcycle_20260314.txt`

结果特征：

- hit 基本落在 `25 cycles`
- miss 没有落在 `<200` 的 bucket 中

这说明：

- 经典 D-cache Flush+Reload 在 `rdcycle` 下重新恢复可分辨性；
- 原来 `rdtime` 下 hit/miss 重叠严重的问题被显著缓解。

### 2.2 `spectre-v1/hist.c`

结果文件：

- `05_spectre_v1_validation/results/sp_spectre_v1_hist_rdcycle_20260314.txt`

核心结果：

- `Arch. access: 54`
- hit 主峰在 `27 cycles`（`946` 次）
- miss 主峰在 `72 cycles`（`1000` 次）

这说明：

> SP 仓库里的前端型 Spectre v1 直方图实验，在当前板子上切到 `rdcycle` 后重新变得清晰可用。

### 2.3 `spectre/spectre.c`

结果文件：

- `05_spectre_v1_validation/results/sp_spectre_data_leak_rdcycle_20260314.txt`

我把程序里的 `rdtime()` 改成了 `rdcycle()`，其余主体保持不变。重新运行后，程序成功逐字泄露：

- `Spectre on RISC-V hardware!`

这说明：

> SP 参考仓库里的经典 Spectre v1 数据泄露 PoC，在当前 `lab-riscv` 板上使用 `perf+mmap+rdcycle` 后已经重新跑通。

这是本轮最重要的结果。

---

## 3. 我们自己的 Spectre 代码重新测试结果

程序：

- `05_spectre_v1_validation/src/exp_spectre_v1_if_demo.c`

我已经把它切到：

- `rdcycle (perf+mmap enabled)`

结果文件：

- `05_spectre_v1_validation/results/exp_spectre_v1_if_demo_rdcycle_lab_riscv_r5_20260314.txt`

5 次运行结果摘要：

- run1: `delta = +339.525`
- run2: `delta = -4.650`
- run3: `delta = +6.625`
- run4: `delta = -22.325`
- run5: `delta = -265.600`

共同特征：

- `ctrl_p50 = atk_p50 = 22400`（所有 run 都基本一致）
- `ctrl_p90 = atk_p90 = 22400` 或接近

解释：

- 这个 fixed-target IF demo 仍然能运行；
- 但即使切到 `rdcycle`，当前实现的统计量仍然高度量化，信号不稳定；
- 和 SP 原始 `spectre/spectre.c` 相比，我们这个版本暂时**还没有达到稳定 PoC** 水平。

因此当前判断是：

- **SP 原始 Spectre v1 data leak 版：已跑通**
- **我们自己的 IF-side fixed-target 版：能跑，但还不稳定**

---

## 4. 当前结论

1. `perf+mmap+rdcycle` 在当前 `lab-riscv` 板上是有效路径。
2. SP 仓库里的：
   - `spectre-v1/hist.c`：恢复清晰直方图
   - `spectre/spectre.c`：成功泄露完整字符串
3. 我们自己的 Spectre IF-side demo 仍需继续调参或改统计方式。

