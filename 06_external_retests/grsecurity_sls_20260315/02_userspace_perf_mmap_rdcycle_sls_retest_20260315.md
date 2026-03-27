# 2026-03-15：grsecurity SLS 实验的 userspace perf+mmap+rdcycle 纠正版复测

## 1. 结论先说

你指出的是对的：

> 之前 kernel module 里直接读 `rdcycle` 得到全 0，不是 phantom 那条“perf+mmap+rdcycle 同进程”路径，所以那个 0 结果不能算有效复测。

这次我已经按 **phantom / spectre 已验证方法** 重做成了**用户态单进程闭环**版本，并上板跑了 3 次完整复测。

新的结果表明：

1. **`rdcycle` 已经正常工作，不再是 0。**
2. **正控稳定成立。**
3. **但 SLS 死路径 load 仍然没有出现稳定正信号。**

也就是说：

- “之前为什么是 0”这个问题已经定位清楚；
- “改成正确 rdcycle 方法后结论是否翻转”为：**没有翻转**。

---

## 2. 为什么之前会全 0

之前错误点在于：

- 我把 `rdcycle` 直接塞进了 kernel module；
- 但这块板子上，`rdcycle` 要正常走字，依赖的是：
  - `perf_event_open(PERF_COUNT_HW_CPU_CYCLES)`
  - `mmap(perf user page)`
  - `ioctl(enable)`
  - 然后**仍在同一个用户进程里**读 `rdcycle`

因此：

> kernel module 内直接读 `rdcycle` ≠ phantom 里验证过的 `perf+mmap+rdcycle` 路径。

所以之前那组“全 0”的 rdcycle 结果，只能说明**那个实现方法不对**，不能说明实验本身无效。

---

## 3. 这次修正后的实现

新代码目录：

- `06_external_retests/grsecurity_sls_20260315/userspace_rdcycle_sls/`

主要文件：

- `exp_userspace_sls_rdcycle.c`
- `Makefile`
- `README.md`

它复刻了原来 `c910_article_kernel` 的核心 victim：

- `forward direct jump`
- `backward direct jump`
- `forward jalr`
- `backward jalr`

每个 victim 都把一条：

```asm
ld t0, 0(a0)
```

放在**架构上不会执行的死路径**里，然后看这条死路径 load 是否把 `target` cache line 带热。

观测通道仍是 **D-cache load timing**，但计时已经改成：

> perf+mmap 使能后的 `rdcycle`

---

## 4. 上板运行方式

板子端目录：

- `/home/debian/paper_userspace_rdcycle_sls`

执行参数：

```bash
./exp_userspace_sls_rdcycle --calib 2000 --trials 3000 --rounds 5 --btb-probe-reps 1024
```

共跑了 3 次完整复测，对应日志：

- `userspace_sls_rdcycle_run1_20260315.log`
- `userspace_sls_rdcycle_run2_20260315.log`
- `userspace_sls_rdcycle_run3_20260315.log`

结果目录：

- `06_external_retests/grsecurity_sls_20260315/userspace_rdcycle_sls/results/`

---

## 5. rdcycle 自检结果

三次运行的 `rdcycle` / `perf read` 自检如下：

| run | rdcycle_delta | perf_delta |
|---|---:|---:|
| run1 | 146,824,465 | 146,791,461 |
| run2 | 148,334,098 | 148,341,211 |
| run3 | 147,815,041 | 147,786,608 |

说明：

- `rdcycle` 明显不再是 0；
- 而且与 `perf read` 的 delta 量级一致；
- 所以这次计时链路是有效的。

---

## 6. 正控结果

正控是：

- 先 flush `target/control`
- 再架构性地多次 load `target`
- 最后 probe `target/control`

跨 3 次运行、共 15 个 round 的聚合结果：

| case | mean delta_mean_cycles |
|---|---:|
| positive control load A / probe A,B | +249.905 |
| positive control load B / probe B,A | +248.561 |

这里的 `delta_mean_cycles = control_mean - target_mean`。

因此：

> 正控稳定为正，并且量级大约是 **+250 cycles**。

这说明：

- cache probe 本身是有效的；
- 新 rdcycle 路径确实能分出热/冷差异。

---

## 7. SLS 死路径实验结果

跨 3 次运行、共 15 个 round 的聚合如下：

| case | mean | median | min | max | n |
|---|---:|---:|---:|---:|---:|
| forward direct jump (no flush-like) | -6.408 | -0.676 | -39.980 | 8.333 | 15 |
| forward direct jump (with flush-like) | -1.271 | -2.293 | -34.467 | 25.154 | 15 |
| backward direct jump (no flush-like) | 7.488 | -1.952 | -27.930 | 59.837 | 15 |
| backward direct jump (with flush-like) | -2.929 | 3.794 | -55.501 | 44.773 | 15 |
| forward jalr (no flush-like) | 3.071 | 3.461 | -24.667 | 20.806 | 15 |
| forward jalr (with flush-like) | 3.463 | 0.660 | -35.383 | 46.515 | 15 |
| backward jalr (no flush-like) | -1.107 | -2.559 | -19.354 | 38.999 | 15 |
| backward jalr (with flush-like) | -11.561 | -2.668 | -61.815 | 18.224 | 15 |

对照正控的 `+~250 cycles`：

- 所有死路径 case 都只在 **几十 cycles 以内摆动**
- 正负号频繁翻转
- 中位数大多贴近 0

因此当前判断很明确：

> 在这套 article-style SLS probe 上，即便改成正确的 perf+mmap+rdcycle 用户态路径，也**没有看到稳定、可重复的正向死路径 load 信号**。

---

## 8. BTB flush-like 附加测试

附加测试结果：

| run | trained | flushed | diff |
|---|---:|---:|---:|
| run1 | 56,563 | 56,832 | +269 |
| run2 | 56,604 | 56,920 | +316 |
| run3 | 56,626 | 56,639 | +13 |

这个差值存在，但量级很小，而且没有强到足以支持“死路径 load 被稳定触发”的结论。

---

## 9. 最终结论

### 9.1 关于“为什么不该是 0”

现在已经确认：

- 你这个质疑是对的；
- 之前为 0 的根因是**测量路径用错了**；
- 改成 phantom 同款的 `perf+mmap+rdcycle` 后，`rdcycle` 已经正常非零。

### 9.2 关于 SLS 结论是否改变

没有改变。

改用正确 rdcycle 路径后：

- 正控稳定；
- 计时有效；
- 但 4 类 jump/jalr 死路径实验仍然没有稳定正信号。

所以目前更稳妥的结论是：

> 这组 grsecurity / article-style SLS 实验，在当前 TH1520 / C910 板子上，**尚未观察到稳定可复现的 straight-line speculative load 痕迹**。

---

## 10. 相关文件

### 新实现

- `06_external_retests/grsecurity_sls_20260315/userspace_rdcycle_sls/exp_userspace_sls_rdcycle.c`
- `06_external_retests/grsecurity_sls_20260315/userspace_rdcycle_sls/README.md`

### 原始结果

- `06_external_retests/grsecurity_sls_20260315/userspace_rdcycle_sls/results/userspace_sls_rdcycle_run1_20260315.log`
- `06_external_retests/grsecurity_sls_20260315/userspace_rdcycle_sls/results/userspace_sls_rdcycle_run2_20260315.log`
- `06_external_retests/grsecurity_sls_20260315/userspace_rdcycle_sls/results/userspace_sls_rdcycle_run3_20260315.log`

### 聚合摘要

- `06_external_retests/grsecurity_sls_20260315/userspace_rdcycle_sls/results/aggregate_summary_20260315.txt`
