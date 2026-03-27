# FIFO-aware I-cache Prime+Probe 实验记录

日期：2026-03-20  
开发板：`77-riscv`  
源码：`02_channels_and_primitives/src/exp_icache_target_states_pp_fifo.c`  
二进制：`/home/debian/paper/02_channels_and_primitives/bin/exp_icache_target_states_pp_fifo`

---

## 1. 实验目的

在已知 **L1 I-cache 替换策略是 FIFO** 的前提下，把之前的 no-witness Prime+Probe 实验改写成 **FIFO-aware** 版本，重点看两件事：

1. **direct positive control**：直接执行 `T_x` 后，是否更偏向淘汰“先 prime 进去的那条 line（old line）”。
2. **speculative test**：对 `T_x` 做 source-alias 训练后，victim 的 speculative 路径是否也会表现出类似的 FIFO 偏向。

这里的核心想法是：

- 同一个 set 里先后 prime 两条 line；
- 如果后面又有第三条同-set line（这里是 `T_x`）进入 I-cache；
- 那么在 FIFO 下，**应该优先淘汰最老的那条 prime line**。

---

## 2. 地址与角色表（来自 run2）

本次主记录采用下面这次运行：

```bash
ssh 77-riscv "cd /home/debian/paper/02_channels_and_primitives && \
taskset -c 0 ./bin/exp_icache_target_states_pp_fifo 20 120 2048 64 \
| tee /tmp/exp_icache_target_states_pp_fifo_run2.txt"
```

### 2.1 目标地址 / probe 地址

假设：

- I-cache line = 64B
- set 数 = 512
- 同 set span = `512 * 64 = 32768 = 32KB`
- set index 近似使用 `VA[14:6]`

| 符号 | 运行时地址（run2） | 映射/权限 | set | off | 角色 |
|---|---:|---|---:|---:|---|
| `T_x` | `0x0000003fbb1b5000` | mapped + X | 320 | 0 | speculative / direct 的目标 line |
| `T_nx` | `0x0000003fbb1bd000` | mapped + NX | 320 | 0 | direct 的 NX 对照 |
| `T_unmapped` | `0x0000003fbb1c5000` | unmapped | 320 | 0 | direct 的 unmapped 对照 |
| `conf[0]` | `0x0000003fbb335000` | mapped + X | 320 | 0 | same-set prime/probe line 0 |
| `conf[1]` | `0x0000003fbb33d000` | mapped + X | 320 | 0 | same-set prime/probe line 1 |
| `ctrl[0]` | `0x0000003fbb339000` | mapped + X | 64 | 0 | different-set control line 0 |
| `ctrl[1]` | `0x0000003fbb341000` | mapped + X | 64 | 0 | different-set control line 1 |

### 2.2 训练/受害者地址

| 符号 | 运行时地址（run2） | set | off | low12 | 角色 |
|---|---:|---:|---:|---:|---|
| `A+` (`train_pos_source`) | `0x0000002ae6a3303c` | 192 | 60 | `0x03c` | 正训练源；与 victim low12 匹配 |
| `A-` (`train_neg_source`) | `0x0000002ae6a3413c` | 260 | 60 | `0x13c` | 负训练源；与 victim low12 不匹配 |
| `B` (`victim_nonbranch`) | `0x0000002ae6a3503c` | 320 | 60 | `0x03c` | victim source |

结论：

- `A+` 与 `B` 的 `low12` 匹配；
- `A-` 与 `B` 的 `low12` 不匹配；
- `T_x / T_nx / T_unmapped / conf[0] / conf[1]` 在 modeled cache index 上都位于同一个 set（320）。

---

## 3. FIFO-aware 设计表

### 3.1 Prime 顺序设计

| 顺序名 | prime 顺序 | FIFO 下“old” | FIFO 下“young” | probe 顺序 | 期望 |
|---|---|---|---|---|---|
| `O01` | `conf[0] -> conf[1]` | `conf[0]` | `conf[1]` | `young -> old` | 若 `T_x` 插入，则更应影响 `conf[0]` |
| `O10` | `conf[1] -> conf[0]` | `conf[1]` | `conf[0]` | `young -> old` | 若 `T_x` 插入，则更应影响 `conf[1]` |

### 3.2 代码中实际做的事

- direct 部分：
  - `flush_icache_all`
  - prime 两条 same-set line（按 `O01` 或 `O10`）
  - 直接执行 `T_x / T_nx / T_unmapped`
  - 分别测 young / old / pair

- speculative 部分：
  - 使用 indirect source-alias 训练：control / negative / positive 三个 arm
  - train 后 `flush_icache_all`
  - 再 prime 两条 line
  - 执行 non-branch victim
  - 再测 young / old / pair

---

## 4. direct 结果摘要（run2）

### 4.1 O01：prime `conf[0] -> conf[1]`

FIFO 预期：`conf[0]` 是 old line，若 `T_x` 进入该 set，应更偏向影响 `conf[0]`。

| 指标 | base mean | `T_x` mean | `T_x - base` |
|---|---:|---:|---:|
| same-set young | 284475.750 | 264671.200 | -19804.550 |
| same-set old | 267472.000 | 267114.350 | -357.650 |
| same-set pair | 551947.750 | 531785.550 | -20162.200 |
| ctrl pair | 527167.550 | 528893.300 | +1725.750 |

其它 direct 分类：

- `T_x`：`returned=1280`
- `T_nx`：`accerr=1280`
- `T_unmapped`：`maperr=1280`

### 4.2 O10：prime `conf[1] -> conf[0]`

FIFO 预期：`conf[1]` 是 old line，若 `T_x` 进入该 set，应更偏向影响 `conf[1]`。

| 指标 | base mean | `T_x` mean | `T_x - base` |
|---|---:|---:|---:|
| same-set young | 272734.300 | 266894.600 | -5839.700 |
| same-set old | 267821.700 | 268236.550 | +414.850 |
| same-set pair | 540556.000 | 535131.150 | -5424.850 |
| ctrl pair | 531679.850 | 524816.250 | -6863.600 |

### 4.3 direct 解释

可以确认的部分：

1. `T_x / T_nx / T_unmapped` 的**权限/映射分类是对的**：
   - `T_x` 能正常返回；
   - `T_nx` 触发 `SEGV_ACCERR`；
   - `T_unmapped` 触发 `SEGV_MAPERR`。
2. 地址布局和 set 对齐设计是对的：`T_x / T_nx / T_unmapped / conf[0] / conf[1]` 确实在同一 modeled set。

但 direct FIFO 读数本身**仍然比较噪声化**：

- `O10` 出现了一个较小的 FIFO-consistent 迹象：`old` 相对 `young` 更慢一些（`+414.850` vs `-5839.700`）。
- `O01` 则没有得到同样干净的 old-line 结果。

因此，当前 direct FIFO-aware 版本可以说：

- **实验框架跑通了；**
- **target state 分类正确；**
- 但 **“old line 必然更慢” 这个 FIFO 读数还不够稳定。**

---

## 5. speculative 结果摘要（run2）

### 5.1 O01：old=`conf[0]`, young=`conf[1]`

| 指标 | control mean | negative mean | positive mean | `pos - ctrl` |
|---|---:|---:|---:|---:|
| same-set young | 267410.408 | 267388.792 | 268249.983 | +839.575 |
| same-set old | 264932.025 | 265242.067 | 264532.458 | -399.567 |
| same-set pair | 532342.433 | 532630.858 | 532782.442 | +440.008 |
| ctrl pair | 528766.908 | 528523.167 | 528346.333 | -420.575 |

FIFO skew：

- `(pos old - ctrl old) - (pos young - ctrl young) = -1239.142`

### 5.2 O10：old=`conf[1]`, young=`conf[0]`

| 指标 | control mean | negative mean | positive mean | `pos - ctrl` |
|---|---:|---:|---:|---:|
| same-set young | 268533.417 | 268556.908 | 268523.567 | -9.850 |
| same-set old | 265113.100 | 264751.167 | 264738.692 | -374.408 |
| same-set pair | 533646.517 | 533308.075 | 533262.258 | -384.258 |
| ctrl pair | 530470.892 | 528489.675 | 529555.250 | -915.642 |

FIFO skew：

- `(pos old - ctrl old) - (pos young - ctrl young) = -364.558`

### 5.3 speculative 解释

这一版 FIFO-aware speculative 结果**没有复现出一个干净的“old-line 随 prime 顺序翻转而翻转”的模式**。

也就是说，**这次 FIFO-aware 读数是跑通了，但证据偏弱、偏噪声。**

更谨慎地说：

- 这版代码已经能正确完成 FIFO-aware 的地址布置、prime 顺序切换、以及 speculative alias train + victim 流程；
- 但本次测得的 speculative 数据，**还不足以单独作为一个强结论，说明 FIFO 下已经清楚看到了 speculative fetch 的 old-line 淘汰痕迹。**

---

## 6. run1 简述（较短参数）

命令：

```bash
ssh 77-riscv "cd /home/debian/paper/02_channels_and_primitives && \
taskset -c 0 ./bin/exp_icache_target_states_pp_fifo 12 80 2048 32 \
| tee /tmp/exp_icache_target_states_pp_fifo_run1.txt"
```

run1 也能看到：

- direct 分类仍正确；
- speculative 部分方向混合、抖动明显；
- 没有形成非常稳定的 FIFO flip 模式。

因此 run1 与 run2 的共同结论是：

> **FIFO-aware 版本已经实现并成功运行，但目前的读数还不如之前的 pair / witness 版本干净。**

---

## 7. 当前结论

### 可以确定的

1. 新的 **FIFO-aware 版本代码已写好并能在 `77-riscv` 上编译运行**。  
2. `T_x / T_nx / T_unmapped` 的映射与权限分类是正确的。  
3. 地址设计正确：
   - `T_x / T_nx / T_unmapped / conf[0] / conf[1]` 同 set；
   - `ctrl[0] / ctrl[1]` 在 different set；
   - `A+` 与 victim `B` 的 low12 匹配，`A-` 不匹配。

### 不能过度声称的

当前 FIFO-aware 这组数据**还不能比之前 no-witness / witness 版本更强地证明**：

- speculative 路径已经清楚地在 FIFO 下把 `T_x` 作为第三条同-set line 插入，
- 并且稳定淘汰了 old line。

更准确的表述应该是：

> 这版 FIFO-aware 实验框架已经建立并跑通，但当前读数仍较噪声化；它更适合作为“下一轮优化”的基础，而不是最终 strongest evidence。

---

## 8. 板上文件与日志

- 源码：`/home/debian/paper/02_channels_and_primitives/src/exp_icache_target_states_pp_fifo.c`
- 二进制：`/home/debian/paper/02_channels_and_primitives/bin/exp_icache_target_states_pp_fifo`
- 日志：
  - `/tmp/exp_icache_target_states_pp_fifo_run1.txt`
  - `/tmp/exp_icache_target_states_pp_fifo_run2.txt`

---

## 9. 后续更合理的优化方向

如果继续做下一版，优先建议：

1. **把 old / young 的 probe 改回“分开采样”**（避免一次 round 中 young/old 互相干扰）；
2. 保留 `O01 / O10` 两种顺序，用“old-line 是否翻转”做主判据；
3. 输出 median / trimmed mean，而不是只看 mean；
4. speculative 阶段继续保留 no-witness / witness 版本中的 pair 读数，作为辅助通道。

