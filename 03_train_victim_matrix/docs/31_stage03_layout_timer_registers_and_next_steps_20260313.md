# 31 Stage-03：布局、计时、寄存器对照与下一步设计（2026-03-13）

## 1. 为什么先做低 12 位 VA 对齐

当前还没有完成 C910 的 BTB/IBP/BHT 索引逆向，所以实验先固定**最容易控制、也最可能参与前端索引的一组地址位**：页内偏移，也就是 VA 低 12 位。

这样做的目的有三点：

1. **先消掉一个大变量**  
   如果训练源 A 和 victim 源 B 连页内偏移都不同，那么即使没有信号，也无法判断是“没有 Phantom”，还是“根本没进同一类预测路径”。

2. **符合 Phantom 论文的第一步做法**  
   在未逆向完整索引函数前，先让训练源和 victim 源具有相同 page offset，是最自然的近似。

3. **和当前 C910 前端结构相匹配**  
   C910 的 I-Cache 是 VIPT，I-side 观测本来就强依赖低位 VA。即使 BTB/IBP 不完全等于低 12 位，先对齐低 12 位仍然是合理的第一层筛选。

结论：  
**低 12 位对齐不是“已经证明 BTB 只看低 12 位”，而是“在未逆向之前先固定最关键、最可控的一组位”。**

---

## 2. 为什么 source instruction 要尽量放在 cache line offset 60

C910 的 I-Cache line 是 64 B，标准 RISC-V 指令是 4 B。  
把 source 指令放在 offset 60，本质上就是把它放成**该 cache line 内最后一条 32-bit 指令**。

### 2.1 线内布局

```text
64 B line

+0x00 ... +0x0f   pkt0
+0x10 ... +0x1f   pkt1
+0x20 ... +0x2f   pkt2
+0x30 ... +0x3f   pkt3

其中：
+0x30  insn
+0x34  insn
+0x38  insn
+0x3c  source inst   <- offset 60

下一条顺序字节：
+0x40  next line start
```

### 2.2 这样放的好处

1. **source 本身完整落在当前 line 内**
2. **顺序 fall-through 恰好从下一条 cache line 开始**
3. **A 和 B 都放在同样的“行尾几何位置”**，减少布局噪声
4. 对 non-branch 训练尤其重要：如果训练语义让前端把 victim 当作“直线执行”，那么被错误取指的路径会干净地落到下一条 line

结论：  
**offset 60 的核心意义不是“magic number”，而是把 source 放到 64B line 的最后一个 4B 槽位，让 fall-through 与 source line 解耦。**

---

## 3. probe 区域为什么单独放置，它和 train / victim 的关系是什么

### 3.1 三类区域的角色

- **train 区域**：反复执行，用来向预测结构写入状态
- **victim 区域**：只执行一次，用来触发是否发生“沿用训练语义”的前端行为
- **probe 区域**：不希望被架构路径执行，只希望它在 attack 时因为瞬态取指而变热

### 3.2 关系图

#### 情况 A：non-branch 训练

```text
train A:  addi / 非分支
victim B: jal / jalr / beq / ret

假设前端沿用 A 的“非分支语义”
=> B 的顺序后继 F 被取指

所以：
probe(F) = victim 的 fall-through
```

#### 情况 B：direct / indirect / conditional / ret 训练

```text
train A:   branch-like source
victim B:  另一种 source

假设前端沿用 A 的“分支语义”
=> 前端会尝试把某个目标 / return-site 当作预测目的地

所以：
probe(F) = 当前矩阵里按“训练语义”定义的目标区域
```

### 3.3 为什么 probe 必须单独放置

如果 probe 和 train/victim 混在同一段里，会有两个问题：

1. **架构执行本身就可能把 probe 热起来**  
   这样 attack/control 差异就不再能解释为瞬态取指。

2. **无法区分“命中是因为正常执行”还是“命中是因为错误预测”**

所以当前设计把 probe 作为**单独的、可计时的执行区域**。  
这样 control 和 attack 之间的唯一区别，就是 victim 前是否做了训练。

---

## 4. xx_pretty.txt 里的 `Address Layout` 和 `Probe Geometry` 是什么意思

### 4.1 Address Layout

它列的是本次 case 的关键代码地址和它们的几何信息：

- `train_source(A)`：训练源指令地址
- `victim_entry(exec)`：victim 实际入口（例如间接分支先要准备寄存器）
- `victim_source(B)`：victim 的源指令地址
- `victim_arch_target`：victim 架构上真正会去的目标
- `probe_target(F)`：我们实际计时的 probe 区域起点

后面的字段：

- `set = (VA >> 6) & 0x1ff`：64B line 下的 I-Cache set 近似编号
- `pkt = (VA >> 4) & 0x3`：该地址落在线内第几个 16B packet
- `off = VA & 0x3f`：该地址在线内的字节偏移

衍生项：

- `A/B low12 match`：A 和 B 的低 12 位是否相同
- `B->F bytes`：victim source 到 probe 的距离
- `B->arch target bytes`：victim source 到架构目标的距离
- `prime_stub_idx`：如果没有 `/dev/cache_ops`，备用的同 set I-Cache prime stub 编号

### 4.2 Probe Geometry

这一段是在描述**probe 这块代码本身跨了多少字节、多少 cache line、多少 set**：

- `start/end`：probe 区域起止地址
- `bytes`：区域大小
- `lines`：跨了多少条 64B I-Cache line
- `sets=...`：覆盖的 set 范围
- `pkt/off`：起始地址所在 line 的 packet/offset

### 4.3 为什么要打印这些字段

因为我们要回答的是“是不是前端把 F 带进 I-Cache 了”，而这个问题对几何布局非常敏感。  
这些字段能让我们快速检查：

1. A/B 是否真的 page offset 对齐  
2. source 是否真的落在 offset 60  
3. probe 是否足够长，是否跨多条 cache line  
4. 是不是出现了不该有的地址重叠

---

## 5. `delta(c-a)` 代表什么，单位是什么

在当前 matrix 中：

- `c` = control mean
- `a` = attack mean
- `delta(c-a) = control_mean - attack_mean`

解释：

- **正值**：attack 比 control 更快，意味着 attack 更可能把 probe 区域提前带进 I-Cache
- **负值**：attack 更慢，通常不支持“攻击使 probe 变热”

### 单位

当前 matrix 的主计时后端是 `rdtime`。  
在代码里 `ticks_per_sec = 3,000,000`，所以：

- 1 tick ≈ 1 / 3,000,000 s
- 1 tick ≈ **333.3 ns**

因此：

- `delta = 3` 约等于 **1.0 µs**
- `delta = 1` 约等于 **0.333 µs**

注意：  
`delta(c-a)` 是**两组 probe 延迟均值之差**，不是 cycles，也不是 ns 直接值。

---

## 6. rdtime 的系统噪声现在大概有多大

基于当前保留的 focus campaign 汇总：

### 6.1 单批次内噪声（过滤掉明显大异常值后）

- `delta_stddev` 中位数约 **3.38 ticks**
- `delta_stddev` 均值约 **3.34 ticks**
- `delta_stddev` 的 90 分位约 **4.38 ticks**

换算成时间：

- 中位噪声约 **1.13 µs**
- 常见范围大约 **1.1 ~ 1.5 µs**

### 6.2 跨批次“中位数再比较”的波动

看 campaign 级 `std_of_delta_median`：

- `r8x5`：中位约 **1.17 ticks**
- `r12x3`：中位约 **0.52 ticks**
- `probe32_r8x3`：中位约 **1.51 ticks**

结论：  
**当前 IF-only 结果里，绝大多数可疑信号只有 ±1~3 ticks 量级，已经和 rdtime 噪声同量级。**  
这就是为什么我们现在必须优先看 `delta_median`、重复批次、以及正负翻转，而不能看一次性均值。

---

## 7. 固件寄存器对照表

## 7.1 基线 0x17f（I-side helper 开） vs 当前 no-prefetch（同为 0x17f，但关 I-side helper）

> 这张表用的是 `00_board_firmware/logs/lab_riscv_boot_hart0log_nowp_noprefetch_20260313.log` 中同一次启动前后的值。  
> `before` 可视为原始基线；`after` 是当前正在用的 no-prefetch/no-I-side-helper 状态。

| 寄存器 / 项目 | 基线：helper 开 | 当前：helper 关 | 说明 |
|---|---:|---:|---|
| firmware hash | `bd2f23c981942636...e37e63d` | `bdf6d61d6afa51b5...c6b43bb` | 前者是原 0x17f；后者是当前 no-prefetch 镜像 |
| `mhcr` | `0x17f` | `0x17f` | 主预测控制位保持不变 |
| `mccr2` | `0xe2490009` | `0xe2490009` | 未变 |
| `mxstatus` | `0xc0638000` | `0xc0638000` | 未变 |
| `mhint` | `0x66e30c` | `0x66620c` | 这里是本次真正动到的 I-side helper 位 |
| `mhint` flags | `iwpe=0 lpe=0 dpld=1 ipld=1 l2pld=1` | `iwpe=0 lpe=0 dpld=1 ipld=0 l2pld=0` | 关闭了 `ipld` / `l2pld` |
| `mhint2` | `0x420000` | `0x420000` | 未变 |
| `mhint4` | `0x410` | `0x410` | 未变 |
| `mcounteren` | `0xffffffff` | `0xffffffff` | 未变 |
| `mcountinh` (before forcing) | `0xfffffff8` | `0xfffffff8` | 未变 |
| `scounteren` (before forcing) | `0x7` | `0x7` | 未变 |
| `mcounterwen` (before forcing) | `0x0` | `0x0` | 未变 |
| `mhpmcr` (before forcing) | `0x0` | `0x0` | 未变 |
| `mhpmsr` (before forcing) | `0x0` | `0x0` | 未变 |
| `mhpmer` (before forcing) | `0x0` | `0x0` | 未变 |
| `shpmcr` (before forcing) | `0x0` | `0x0` | 未变 |
| `shpmsr` (before forcing) | `0x0` | `0x0` | 未变 |
| `shpmer` (before forcing) | `0x0` | `0x0` | 未变 |
| `shpm_inh` (before forcing) | `0x0` | `0x0` | 未变 |
| `mcountinh` (after forcing) | `0xfffffff0` | `0xfffffff0` | 未变 |
| `scounteren` (after forcing) | `0xf` | `0xf` | 未变 |
| `mcounterwen` (after forcing) | `0xd` | `0xd` | 未变 |
| `mhpmcr` (after forcing) | `0x2c03` | `0x2c03` | 未变 |
| `mhpmsr` (after forcing) | `0x2c02` | `0x2c02` | 未变 |
| `mhpmer` (after forcing) | `0xfffffffffffffffe` | `0xfffffffffffffffe` | 未变 |
| `shpmcr` (after forcing) | `0x2c03` | `0x2c03` | 未变 |
| `shpmsr` (after forcing) | `0x2c02` | `0x2c02` | 未变 |
| `shpmer` (after forcing) | `0xfffffffffffffffe` | `0xfffffffffffffffe` | 未变 |
| `shpm_inh` (after forcing) | `0x0` | `0x0` | 未变 |

### 说明：为什么会有多个 `mhint*`

这些是 T-Head 的厂商扩展 CSR。  
单个 hint CSR 放不下所有微架构提示位，所以被拆成 `mhint / mhint2 / mhint3 / mhint4` 等多个寄存器。  
当前我们实际观察到变化的是 `mhint`，而 `mhint2/mhint4` 在这轮 no-prefetch 修改中未变化。

## 7.2 早期 predictor-reduced 固件（0x10f）

这版用于最初的 `0x17f / 0x10f` A/B 对照，但没有留下和上表同粒度的完整 CSR dump。  
目前确认的只有：

| 项目 | 值 |
|---|---|
| firmware hash | `c38b5bec0a4b670116a6d670c3647948d28239b2db27981680bc3383ba692652` |
| `mhcr` | `0x10f` |
| 作用 | predictor-reduced，对照 `0x17f` |

所以：  
**对 0x10f 我们只能做“实验结果级对照”，不能做“完整 CSR 位级对照”。**

---

## 8. 开启预测 / 关闭预测 的结果对照

## 8.1 0x17f vs 0x10f（这是目前最严格的“预测相关 A/B”）

来源：`results/full_if_matrix_20260309/summary/fwab_shortlist_compare_20260309.csv`

| case | 0x17f round-med delta | 0x10f round-med delta | 0x17f round-med p90 | 0x10f round-med p90 | 判断 |
|---|---:|---:|---:|---:|---|
| `train_conditional__victim_conditional` | `0.146` | `-3.052` | `1.500` | `-6.500` | 最弱保留 |
| `train_direct__victim_indirect` | `-2.906` | `0.474` | `-4.500` | `-2.000` | 排除 |
| `train_indirect__victim_conditional` | `-2.854` | `-3.729` | `2.000` | `-3.000` | 排除 |
| `train_nonbranch__victim_indirect` | `-0.047` | `-1.318` | `2.000` | `-2.000` | 证据不足 |
| `train_ret__victim_conditional` | `-0.396` | `-2.000` | `6.500` | `-1.000` | 弱备选 |

结论：  
**没有任何一个组合通过了干净的 predictor on/off 验证。**

## 8.2 原始 0x17f 快速扫 vs 当前 no-prefetch/postreboot-r8

> 这组不是严格 A/B：左边只有 `count=2`，右边是 `count=8`。  
> 它只能帮助看趋势，不能单独当结论。

来源：

- `summary/full_if_matrix_screen_20260313_current_summary.csv`
- `summary/full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_r8_summary.csv`

| case | baseline count | baseline delta_median | baseline pos/neg | nowp count | nowp delta_median | nowp pos/neg |
|---|---:|---:|---:|---:|---:|---:|
| `train_direct__victim_conditional` | 2 | -0.375 | 1/1 | 8 | 2.458 | 6/2 |
| `train_direct__victim_direct` | 2 | -0.958 | 0/2 | 8 | 1.938 | 6/2 |
| `train_direct__victim_indirect` | 2 | 2.458 | 2/0 | 8 | 1.792 | 5/3 |
| `train_nonbranch__victim_conditional` | 2 | 0.292 | 1/1 | 8 | -1.146 | 3/5 |
| `train_nonbranch__victim_direct` | 2 | 3.646 | 1/1 | 8 | 2.083 | 6/2 |
| `train_nonbranch__victim_indirect` | 2 | 3.271 | 2/0 | 8 | 1.458 | 4/4 |
| `train_nonbranch__victim_ret` | 2 | 3.750 | 2/0 | 8 | 2.021 | 5/3 |
| `train_ret__victim_conditional` | 2 | 3.062 | 2/0 | 8 | -0.729 | 3/5 |

这张表说明的是：  
**即使把 I-side helper 关掉，某些 case 仍会在单轮上出现正值；但这些正值在重复 campaign 中会翻转，说明它们还不是稳定信号。**

## 8.3 最终稳定性结论

来源：`focus_stability_20260313_3campaign_compare.csv`

| case | r8x5 median | r12x3 median | probe32_r8x3 median | all_positive | all_nonnegative |
|---|---:|---:|---:|---|---|
| `train_direct__victim_conditional` | -1.917 | -0.542 | -1.062 | no | no |
| `train_direct__victim_direct` | -2.188 | 0.156 | -0.385 | no | no |
| `train_direct__victim_indirect` | 0.250 | -1.510 | -1.625 | no | no |
| `train_nonbranch__victim_conditional` | 0.406 | -0.833 | -1.115 | no | no |
| `train_nonbranch__victim_direct` | -0.854 | -1.552 | -1.885 | no | no |
| `train_nonbranch__victim_indirect` | -0.490 | -0.156 | 0.521 | no | no |
| `train_nonbranch__victim_ret` | 0.854 | -0.438 | -1.510 | no | no |
| `train_ret__victim_conditional` | -2.302 | -1.823 | -1.094 | no | no |

最终结论：  
**当前 Stage-03 没有任何一个组合在多个 campaign 中保持稳定正向。**

---

## 9. 如果 rdtime 不够精细，能不能改用 perf 的 I-cache hit/miss

可以，但目前只能作为**辅证**，不能替代主判据。

### 9.1 为什么“可以”

`exp_branch_icache_trace_ab.c` 已经实现了以下 perf 读法：

- `PERF_COUNT_HW_CPU_CYCLES`
- `PERF_COUNT_HW_INSTRUCTIONS`
- `PERF_COUNT_HW_BRANCH_INSTRUCTIONS`
- `PERF_COUNT_HW_BRANCH_MISSES`
- `PERF_COUNT_HW_CACHE_L1I / READ / ACCESS`
- `PERF_COUNT_HW_CACHE_L1I / READ / MISS`

也就是说，代码层面已经支持把 L1I access/miss 当作辅助观测。

### 9.2 为什么现在还不能把它当主结论

1. **这块板子的 PMU / SBI PMU 路径不够干净**
2. `perf_event_open` 原始读值在这块板上还有 bit63 污染，需要软件清理
3. 即使读到了 L1I access/miss，也还没有完全确认它和我们要的“瞬态 fetch 到 F”是一一对应的

### 9.3 正确做法

下一步建议是：

1. **保留 rdtime probe 作为主信号**
2. **把 L1I access / miss 加进 matrix 做辅助表**
3. 只在下面这种情况下才把 case 提升为候选：
   - `delta_median` 同方向稳定
   - `L1I access/miss` 也同方向变化
   - 正负对照训练依然成立

---

## 10. 如果 IF 看不出来，Decode 阶段实验该怎么改

## 10.1 和 IF 阶段的根本区别

### IF 阶段

我们现在测的是：

> victim 执行后，probe 区域是否因为“被取指”而变快

问题是：  
**单看 I-Cache，fetch 和 prefetch 很难彻底分开。**

### Decode 阶段

Decode 阶段要回答的是：

> probe 区域不只是进 I-Cache，而是真的进入了更深一层前端结构

所以 ID 实验不能再只看“probe 代码快没快”，而要看**decode 专属的结构或事件**。

## 10.2 在 C910 上，ID 观测和 IF 观测有哪些不同

1. **不能再把 I-Cache 变热本身当结论**
2. 最好让 control/attack 两边的 I-Cache 状态尽量一致
3. 需要一个比 I-Cache 更靠后的信号：
   - PMU 的 decode/front-end event（如果能找到）
   - 或者某个 decode 相关结构的冲突/驱逐效应

## 10.3 对 C910 的现实判断

当前公开材料里，C910 明确有：

- I-Cache
- predecode array

但**没有像 AMD/Intel 那样公开、可直接利用的 uop cache 观测接口**。  
而 `predecd_array` 是 refill 时生成并随 I-Cache line 存储的静态信息，它不是一个“动态 decoded-uop 缓存”，所以它**不能直接当成论文里 μop-cache 那种 ID 观测通道**。

因此对 C910 来说，纯 ID 通道的难度比 x86 大很多。

## 10.4 更实际的下一步设计

### 路线 A：先把 IF 设计修正到论文更一致

1. direct / conditional case 改成真正的镜像 `C'`
2. 增加正负对照训练：
   - alias training
   - non-alias training
3. 主判据用 `delta_median`，辅以 L1I perf

### 路线 B：如果 IF 仍然不稳定，直接跳到 EX

即在 probe target 里放入**单次 load**，再用 D-Cache Prime+Probe 看是否有瞬态访问。  
这是更强的信号，因为它要求错误路径至少到达 execute，而不是只到 fetch。

### 路线 C：如果一定要做 ID

只能优先走 PMU：

1. 先系统枚举 C910 可用 perf 事件
2. 找 front-end/decode/redirect/stall 相关事件
3. 设计 attack/control，使 I-Cache 命中条件相同，只让 decode 路径不同

在当前阶段，**路线 B 的性价比高于路线 C**。

---

## 11. 现阶段的直接结论

1. **低 12 位对齐 + source offset 60 + probe 独立区域** 是为了先把前端几何关系固定住，减少布局噪声。
2. `delta(c-a)` 是 `control_mean - attack_mean`，当前单位是 `rdtime` tick，约 **333 ns / tick**。
3. 当前 `rdtime` 噪声常见在 **3~4 ticks**，和很多弱阳性信号同量级。
4. `mhcr` 本身并没有在 no-prefetch 镜像里改变，真正变的是 `mhint` 中的 `ipld/l2pld`。
5. **IF-only 结果仍不足以证明 C910 上存在稳定的 Phantom 点。**
6. 下一步优先级应为：
   - 先补 `matrix + perf(L1I)` 辅证
   - 再做更 paper-faithful 的 `C'` 镜像布局
   - 如果仍不稳，直接转 EX/D-Cache 通道
