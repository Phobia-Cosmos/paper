# PP collision/reference numbers (L1 I-cache + L2 cache, no cache_ko) — 2026-03-23

> 目标：给出在**不开启 cache.ko / 不依赖 `/dev/cache_ops`** 时，Prime+Probe 成功碰撞与对照未碰撞时的参考数值，方便后续判断“是真实信号还是系统噪声”。
>
> 本文只保留**用户态可直接使用且效果最明显**的 prep 方法：
> - **L1 I-cache**：以 `icache_iva` 为主，`fence_i` 作为补充参考
> - **L2 cache**：以 `fence` 和 `icache_iva` 为主（`fence_i` 在本轮更弱，因此不作为主推荐）

---

## 1. 实验环境与前提

- Board: `lab-riscv` / `revyos-meles`
- Kernel: `Linux 6.6.119-th1520`
- Arch: `riscv64`
- Date: **2026-03-23**
- perf sysctl:
  - `perf_event_paranoid=2`
  - `perf_user_access=1`
- 本轮测量时：
  - **L1 测量显式卸载了 `cache_ops` 模块**，确保 `cache_ops=off`
  - **L2 测量显式选择 no-cache-ko prep mode**（`fence`/`icache_iva`），因此不走 `/dev/cache_ops`

---

## 2. 代码入口（本次数值来自哪里）

### 2.1 Timer backend
- `02_channels_and_primitives/include/timer_backend.h`
- `02_channels_and_primitives/src/timer_backend.c`

本轮已补入：
- `rdcycle`
- `rdtime`
- `rdinstret`

其中：
- `rdcycle` / `rdinstret` 在这块板子上都依赖 **perf-assisted enable** 路径
- `rdtime` 直接可读

### 2.2 L2 PP
- `02_channels_and_primitives/src/exp_l2_prime_probe.c`
- binary: `bin/exp_l2_prime_probe_thp`

### 2.3 L1 I-cache PP 数值参考
- `02_channels_and_primitives/src/exp_icache_target_states_pp_singleline_min.c`
- binary: `bin/exp_icache_target_states_pp_singleline_min`

说明：
- 这份 L1 数值参考用的是**single-line FIFO probe 正控**，因为它输出最直接，适合给后续使用做阈值感知。
- 当前我们关心的是：
  - `same_base`：同组、无碰撞基线
  - `same_tx`：同组、发生碰撞后的 probe 值
  - `ctrl_base`：different-set 基线
  - `ctrl_tx`：different-set + target 执行，对照噪声值

---

## 3. L2 cache：推荐参考值（THP, no-cache-ko）

### 3.1 固定测试参数
命令模板：
```bash
./bin/exp_l2_prime_probe_thp 160 3 1 2 3 1 <timer> <prep_mode>
```

含义：
- allocator = THP
- set = 3
- victim_lines = 1
- attacker/victim CPU = 2/3
- probe_slot = 1
- rounds = 160
- no-cache-ko prep mode = `fence` 或 `icache_iva`

### 3.2 主推荐方法一：`fence`

| Timer | ctrl median | victim median | delta median | 结论 |
|---|---:|---:|---:|---|
| rdcycle | 111 | 2882 | +2771 | **强分离** |
| rdtime | 3 | 4 | +1 | **可分离，但很弱** |
| rdinstret | 2 | 2 | 0 | **基本无分离** |

对应原始观察：
- `rdcycle + fence`
  - `control`: median `111`
  - `victim`: median `2882`
  - `result`: visible
- `rdtime + fence`
  - `control`: median `3`
  - `victim`: median `4`
  - `result`: visible
- `rdinstret + fence`
  - `control`: median `2`
  - `victim`: median `2`
  - `result`: not clearly separated

### 3.3 主推荐方法二：`icache_iva`

| Timer | ctrl median | victim median | delta median | 结论 |
|---|---:|---:|---:|---|
| rdcycle | 115 | 2886 | +2771 | **强分离** |
| rdtime | 0 | 5 | +5 | **清楚可分离** |
| rdinstret | 2 | 2 | 0 | **基本无分离** |

对应原始观察：
- `rdcycle + icache_iva`
  - `control`: median `115`
  - `victim`: median `2886`
  - `result`: visible
- `rdtime + icache_iva`
  - `control`: median `0`
  - `victim`: median `5`
  - `result`: visible
- `rdinstret + icache_iva`
  - `control`: median `2`
  - `victim`: median `2`
  - `result`: not clearly separated

### 3.4 L2 结论

#### 最适合后续做“信号/噪声”人工判别的组合
1. **rdcycle + fence**
2. **rdcycle + icache_iva**
3. **rdtime + icache_iva**

#### 不推荐作为 L2 PP timer 的组合
- **rdinstret**：在 L2 上几乎完全平，`ctrl == victim == 2`

---

## 4. L1 I-cache：参考值（single-line FIFO probe, no-cache-ko）

### 4.1 固定测试参数
命令模板：
```bash
./bin/exp_icache_target_states_pp_singleline_min 64 4096 512 <timer> <prep_mode>
```

含义：
- samples = 64
- train_reps = 4096
- batch_reps = 512
- prep mode = `fence_i` 或 `icache_iva`
- 测量时 `cache_ops` 模块已卸载

说明：
- `abs-batch` 是 **512 次 probe 批量总值**
- `abs-per-probe` 是 **归一化到单次 probe** 的值，更方便做直觉判断
- `same_tx - same_base` 越大，说明 same-set 碰撞越明显
- `ctrl_tx - ctrl_base` 接近 0 越好，说明 different-set 对照噪声越小

---

### 4.2 L1 方法一：`fence_i`

#### rdcycle
- `same_base = 46259.672`
- `same_tx   = 65642.078`
- `ctrl_base = 45569.656`
- `ctrl_tx   = 46506.188`

归一化到单 probe：
- `same_base = 90.351`
- `same_tx   = 128.207`
- `ctrl_base = 89.003`
- `ctrl_tx   = 90.832`

关键差值：
- `same_tx - same_base = +19382.406` batch / `+37.856` per-probe
- `ctrl_tx - ctrl_base = +936.531` batch / `+1.829` per-probe

结论：**rdcycle + fence_i 在 L1 I-cache 上有清楚碰撞信号。**

#### rdtime
- `same_base = 99.453`
- `same_tx   = 99.609`
- `ctrl_base = 99.359`
- `ctrl_tx   = 99.453`

归一化到单 probe：
- `same_base = 0.194`
- `same_tx   = 0.195`
- `ctrl_base = 0.194`
- `ctrl_tx   = 0.194`

关键差值：
- `same_tx - same_base = +0.156` batch / `+0.0003` per-probe
- `ctrl_tx - ctrl_base = +0.094` batch / `+0.0002` per-probe

结论：**非常弱，接近噪声边界，不建议作为 L1 主参考。**

#### rdinstret
- `same_base = 16384.000`
- `same_tx   = 16384.000`
- `ctrl_base = 16384.000`
- `ctrl_tx   = 16479.266`

归一化到单 probe：
- `same_base = 32.000`
- `same_tx   = 32.000`
- `ctrl_base = 32.000`
- `ctrl_tx   = 32.186`

关键差值：
- `same_tx - same_base = 0.000`
- `ctrl_tx - ctrl_base = +95.266` batch / `+0.186` per-probe

结论：**不适合作为 L1 PP timer。**

---

### 4.3 L1 方法二：`icache_iva`

#### rdcycle
- `same_base = 47495.500`
- `same_tx   = 65041.797`
- `ctrl_base = 49141.219`
- `ctrl_tx   = 46226.922`

归一化到单 probe：
- `same_base = 92.765`
- `same_tx   = 127.035`
- `ctrl_base = 95.979`
- `ctrl_tx   = 90.287`

关键差值：
- `same_tx - same_base = +17546.297` batch / `+34.270` per-probe
- `ctrl_tx - ctrl_base = -2914.297` batch / `-5.692` per-probe

结论：**rdcycle + icache_iva 在 L1 I-cache 上也很清楚。**

#### rdtime
- `same_base = 98.078`
- `same_tx   = 99.953`
- `ctrl_base = 98.562`
- `ctrl_tx   = 96.953`

归一化到单 probe：
- `same_base = 0.192`
- `same_tx   = 0.195`
- `ctrl_base = 0.193`
- `ctrl_tx   = 0.189`

关键差值：
- `same_tx - same_base = +1.875` batch / `+0.0037` per-probe
- `ctrl_tx - ctrl_base = -1.609` batch / `-0.0031` per-probe

结论：**比 `rdtime + fence_i` 更好，是当前 L1 no-cache-ko 下更适合保留的 rdtime 参考。**

#### rdinstret
- `same_base = 16384.000`
- `same_tx   = 16574.859`
- `ctrl_base = 16479.406`
- `ctrl_tx   = 16479.203`

归一化到单 probe：
- `same_base = 32.000`
- `same_tx   = 32.373`
- `ctrl_base = 32.186`
- `ctrl_tx   = 32.186`

关键差值：
- `same_tx - same_base = +190.859` batch / `+0.373` per-probe
- `ctrl_tx - ctrl_base = -0.203` batch / ~`0` per-probe

结论：
- 这说明 **rdinstret 并不是完全“死平”**；在这条 L1 路线上，`icache_iva` 下能看到一个小的 same-set-only shift。  
- 但它本质上仍然**不是理想的时间源**，更像“退休指令数被路径细节带偏”的副产物，可靠性仍远低于 rdcycle/rdtime。

---

## 5. 当前建议：后续如果你要人工看数值，优先看什么？

### 5.1 L2
优先顺序：
1. **rdcycle + fence**
2. **rdcycle + icache_iva**
3. **rdtime + icache_iva**

可直接记忆的典型范围：
- `rdcycle` 成功碰撞：大约 **2880+**
- `rdcycle` 未碰撞 ctrl：大约 **110~115**
- `rdtime + icache_iva` 成功碰撞：大约 **5**
- `rdtime + icache_iva` 未碰撞 ctrl：大约 **0**
- `rdinstret`：**基本都是 2**，不建议用

### 5.2 L1 I-cache
优先顺序：
1. **rdcycle + fence_i**
2. **rdcycle + icache_iva**
3. **rdtime + icache_iva**

可直接记忆的典型范围（按 singleline_min 当前参数）：
- `rdcycle + fence_i`：
  - 碰撞成功 `same_tx` 约 **128 / probe**
  - 未碰撞 `same_base` 约 **90 / probe**
  - different-set ctrl 约 **89~91 / probe**
- `rdcycle + icache_iva`：
  - 碰撞成功 `same_tx` 约 **127 / probe**
  - 未碰撞 `same_base` 约 **93 / probe**
  - ctrl 约 **90~96 / probe**
- `rdtime + icache_iva`：
  - 碰撞成功 `same_tx` 约 **0.195 / probe**
  - 未碰撞 `same_base` 约 **0.192 / probe**
  - ctrl 约 **0.189~0.193 / probe**
- `rdinstret`：
  - 约 **32 / probe** 为主，不适合拿来做主 timer

---

## 6. 这次同时改了哪些代码

### 已改并可 review
- `02_channels_and_primitives/include/timer_backend.h`
- `02_channels_and_primitives/src/timer_backend.c`
  - 加入 `rdinstret` backend
- `02_channels_and_primitives/src/exp_l2_prime_probe.c`
  - 已支持 `rdinstret` 参数解析
  - 已直接回答文件里的 TODO
- `02_channels_and_primitives/src/exp_probe_capabilities.c`
  - 已直接回答 TODO
- `02_channels_and_primitives/src/exp_icache_target_states_pp.c`
  - 已支持显式 timer/prep 选择（向后兼容）
  - 已直接回答 TODO
- `02_channels_and_primitives/src/exp_icache_target_states_pp_singleline_min.c`
  - 新增显式 timer/prep 选择
  - 新增 absolute collision/control 输出，便于做数值参考
- `02_channels_and_primitives/Makefile`
  - 已加入 `exp_icache_target_states_pp_singleline_min` 构建目标

---

## 7. 总结（一句话版）

- **L2**：`rdcycle` 最强，`rdtime` 次之，`rdinstret` 基本不可用。  
- **L1 I-cache**：`rdcycle` 仍然最强；`rdtime` 在 `icache_iva` 下还能勉强给出可参考差值；`rdinstret` 不适合作为主 timer。  
- **不开 cache.ko 时，最值得保留的用户态 prep**：
  - **L2**：`fence`、`icache_iva`
  - **L1 I-cache**：`fence_i`、`icache_iva`（其中 `icache_iva` 更适合作 rdtime 参考）

