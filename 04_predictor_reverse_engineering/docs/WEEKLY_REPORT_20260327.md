# TH1520 / C910 本周实验路径总结（2026-03-27）

## 0. 一句话摘要

本周工作的核心转折是：

> **从“直接做 train-victim 攻击验证”转向“先逆向具体预测结构，再按结构重设计实验”。**

原因是：早期直接实验里，单靠 `rdcycle` 很难分辨噪声与真实冲突；而且后来确认 `direct / conditional / indirect / ret` 依赖的预测结构并不相同，若不先把 BTB / BHT / IBP / RAS 的 index 逻辑拆清楚，就很难得到可解释、可复现的攻击结果。

---

## 1. 本周工作主线

可以按下面 4 个阶段汇报：

1. **先做直接攻击验证，发现现象不够稳定**
2. **转向 BTB 结构逆向，并改用 perf 作为主观测通道**
3. **确认 BTB 的 index 行为，并验证用户态可以影响内核态 BTB**
4. **回到整体攻击设计，发现需要继续分别分析 BHT / IBP / RAS，并补齐 KASLR 攻击前提**

---

## 2. 阶段一：最开始直接做 train-victim 组合实验

### 2.1 最初思路

最开始是希望直接验证：

- 某种训练指令组合是否能让 victim 在前端发生错误取指/错误预测；
- 再通过 timing 观测是否存在可利用的微架构痕迹。

这条路线本质上是想直接复现实验论文中的攻击效果。

### 2.2 遇到的问题

很快遇到两个核心问题：

1. **只用 `rdcycle` 观测时，单次 delta 很小**
   - 很难判断看到的是噪声，还是预测结构真的被影响。
2. **不同 victim 指令类型依赖的预测结构不同**
   - `direct` 更偏 BTB / target predictor
   - `conditional` 需要 BHT + BTB
   - `indirect` 需要 IBP
   - `ret` 需要 RAS

因此，早期那种“统一实验模板”其实把不同结构混在了一起。

### 2.3 阶段性结论

> **如果不先分析结构本身，只做 end-to-end timing，很难得到强结论。**

所以后续策略改成：

> **先逆向 BTB / BHT / IBP / RAS 的 index 与冲突条件，再回头做攻击设计。**

---

## 3. 阶段二：转向 BTB 结构逆向，并把观测通道切到 perf

### 3.1 为什么先做 BTB

先做 BTB 的原因：

- 早期 direct-jump 类实验最直接对应 BTB / target prediction；
- BTB 的 PC 可控性最强，最适合作为第一步结构逆向对象；
- 如果连 BTB 的冲突地址都不能稳定构造，后面的复杂实验就没有基础。

### 3.2 方法变化

本周一个重要方法变化是：

- **之前：主要依赖 `rdcycle`**
- **之后：把 `perf` 事件作为主要判据**

原因是：

- `rdcycle` 更接近 probe 单次外部耗时，但差值短、易受噪声影响；
- `perf` 能直接看 `branch-miss`、`inst_branch_mispredict`、`ifu_stalled_cycle` 等统计量，更适合判断“冲突是否真的发生”。

### 3.3 与 `../os` 的结合

`../os/microarch_event/C910_PMU_event_analysis.md` 和 `README.md` 提供了本周实验的重要基础：

- 明确了 C910 / TH1520 上一批可用 PMU 事件；
- 给出了 IFU / BTB / frontend stall 相关 raw event 的 RTL 对应；
- 帮助我们把“纯 timing 现象”转成“可计数的微结构事件变化”。

这一步的意义是：

> **实验不再只看慢了多少，而是开始看“哪类前端事件增加了”。**

同时需要保留一个重要注记：

- `../os` 里的 PMU 分析表明，部分 perf 事件的**软件命名**与 RTL 里的**真实连线语义**可能并不完全一致；
- 因此后续汇报时更稳妥的说法应是：
  - 我们把这些 raw/perf 事件当作 **frontend / BTB / branch-related proxy**；
  - 真正的方向预测、目标预测、IFU stall 归因还要继续结合 RTL 和微基准细分。

---

## 4. 阶段三：BTB 结构分析与板上验证

## 4.1 RTL 侧得到的 BTB 候选模型

基于 OpenC910 RTL，本周得到的关键候选结论是：

- `BTB index` 候选更像 `PC[12:3]`
- 但阵列实例上又存在 `9-bit row` 的歧义

因此板上需要区分两个假设：

- **H10：10-bit index**
- **H9：只有 9-bit row 真正有效**

### 4.2 为什么要做 10-bit vs 9-bit 区分

因为这直接决定：

- 哪些地址会与 victim 冲突；
- eviction set 应该按什么周期构造；
- 后面用户态是否能精确扰动内核态对应 BTB entry。

### 4.3 板上主要结论

目前板上行为总体更支持：

> **BTB 使用 `PC[12:3]` 的 10-bit index。**

也就是说：

- 不是单纯的 9-bit row 模型；
- 用户态确实可以构造更精细的 BTB 冲突地址。

### 4.4 关键结果（可直接放 PPT）

#### 单 victim

| 模式 | cycles / probe |
|---|---:|
| self | 1959.567 |
| control | 2031.914 |
| row9 | 2008.918 |
| exact | 2032.716 |

可讲的重点：

- `exact - self = +73.149 cycles/probe`
- 说明“精确冲突组”对 victim 的影响明显强于自训练基线。

#### dual-victim A

| 模式 | cycles / probe |
|---|---:|
| self | 1888.438 |
| control | 1916.598 |
| exactB(peer) | 1959.995 |
| exactA(self-exact) | 2024.858 |

可讲的重点：

- `exactA - exactB = +64.863`
- dual-victim 设计进一步增强了对 **10-bit index** 的支持。

### 4.5 本阶段结论

本阶段可以明确汇报：

1. **BTB 地址冲突实验已经基本做通**
2. **BTB index 更像 10-bit，而不是 9-bit row**
3. **用户态不仅能构造用户态内部冲突，也能影响内核态 BTB**

---

## 5. 阶段四：为什么回到原实验后，攻击现象仍然不够强

BTB 冲突做出来之后，又回到最初的攻击实验思路，结果发现：

> **即使预先构造了 BTB 地址冲突，观测通道依然不够明显。**

### 5.1 现在的理解

这并不表示 BTB 分析失败，而是说明：

> **“BTB 冲突成功” ≠ “任何 victim 都会出现强前端时间通道”。**

### 5.2 原因

不同指令依赖的结构不同：

| 指令类型 | 主要预测结构 |
|---|---|
| direct | BTB / target predictor |
| conditional | BHT + BTB |
| indirect (`jalr`) | IBP |
| ret | RAS |

因此，如果：

- 用 BTB 的地址冲突方法去解释 `indirect` 或 `ret`；
- 或者把 conditional 的现象仅归因于 BTB；

那么实验设计就会失真。

### 5.3 本阶段最重要的认识

> 之前实验看不到强结论，不一定是“没有微架构影响”，更可能是“没有命中正确的预测结构”。

这也是本周实验路线最重要的方法论变化。

---

## 6. 阶段五：开始拆分分析 BHT / IBP / RAS

## 6.1 BHT：已经完成的工作

本周已经对 BHT 做了第一轮 RTL 拆解：

- BHT 不是一个单体结构；
- 至少要拆成：
  - **selector array**
  - **predict array**
  - **GHR**

当前理解：

| 子结构 | 作用 | 关键特征 |
|---|---|---|
| selector | 选择 taken-bank / nt-bank | 更像 PC-only |
| predict array | 保存 2-bit 方向计数器 | 强依赖 GHR + PC 低位 |
| GHR | 记录全局历史 | 决定 predictor 上下文 |

### 6.2 BHT 的板上初步结论

selector 实验中，`128-step` 的 alias 结果显著强于 `64-step`：

| experiment | group | r1b |
|---|---|---:|
| selector64 | control | 24694 |
| selector64 | alias | 24424 |
| selector128 | control | 26552 |
| selector128 | alias | 542531 |

可汇报为：

> **BHT selector 的外部行为也更像 10-bit / `PC[12:3]` 风格，而不是 64-step。**

### 6.3 当前还没解决的部分

BHT predictor-array 目前还没有找到稳定的冲突组。

说明：

- BHT 的 selector 比较容易做成 PC-only 冲突；
- predictor-array 不能简单套用“纯地址冲突”模型，必须把 `history / GHR / bank / offset` 一起固定。

### 6.4 IBP / RAS 当前状态

目前的最新理解是：

- `indirect` 应进入 **IBP** 分析路径；
- `ret` 应进入 **RAS** 分析路径；
- 不能继续用 BTB 逻辑统一解释它们。

因此后续要专门为：

- `jalr` 设计 IBP 冲突/污染微基准；
- 为 `call/ret` 设计 RAS 深度、污染、恢复实验。

---

## 7. 阶段六：KASLR 攻击前提与用户/内核地址桥接

除了预测结构本身，本周还分析了后续 KASLR/跨域攻击需要的前提条件。

### 7.1 当前认识

如果希望走向更完整的攻击，需要弄清楚两类对象：

1. **kernel image**
2. **physmap / direct map**

因为很多跨域攻击最终都依赖：

- 目标内核代码或内核数据在什么地址；
- 用户页怎样映射到物理页；
- 内核如何通过 direct-map alias 访问同一 backing page。

### 7.2 本周已经验证的部分

基于 `demo_va_same_pa` 与新增 bridge 模块，本周已经证明：

- user page 可以被内核 pin；
- 内核可以返回该页的 **PFN / 物理地址 / kernel direct-map alias**；
- 内核通过 direct-map alias 改写该页后，用户态能立刻观察到内容变化。

这说明：

> **user page -> phys -> kernel direct map -> user observe** 这条桥接链路已经在板上功能验证成功。

### 7.3 这对后续攻击设计的意义

它说明后续若要参考 Inception / Retbleed 一类思路，至少已经具备两点基础：

1. 能明确讨论 user / kernel 是否共用某些前端预测状态；
2. 能明确讨论 physmap / kernel alias 在本板上的可达性与验证方法。

不过当前仍需注意：

- 已知 physmap 基址并不等于自动知道某个 user page 的 kernel alias；
- 如果没有 PFN/PA，仍然需要内核协助或其他信息泄露手段。

---

## 8. 本周代码与目录上的进展

为了后续继续做结构化实验，本周还完成了代码重构：

- `04_predictor_reverse_engineering/btb/`
- `04_predictor_reverse_engineering/bht/`
- `04_predictor_reverse_engineering/ibp/`
- `04_predictor_reverse_engineering/ifu/`
- `04_predictor_reverse_engineering/demo/`
- `04_predictor_reverse_engineering/common/`

这样做的好处是：

- BTB / BHT / IBP / IFU / demo 不再混在一起；
- 每个目录只负责一个结构或一个验证任务；
- 后续更适合继续做结构级汇报和实验收敛。

---

## 9. 到目前为止可以稳定给出的结论

### 9.1 已经比较稳的结论

1. **早期只做 end-to-end timing 的实验设计不够精细**
2. **TH1520 / C910 的 BTB 外部行为更像 10-bit index**
3. **用户态可以构造 BTB 冲突，并影响内核态相关 BTB 状态**
4. **仅有 BTB 冲突并不足以解释所有 victim 的行为**
5. **conditional / indirect / ret 必须分别看 BHT / IBP / RAS**
6. **user page 与 kernel direct-map alias 的桥接链路已做通**

### 9.2 还不能下死结论的部分

1. BHT predictor-array 的精确 index 还没板上坐实
2. IBP 的 history / target / site 组合索引还没正式完成
3. RAS 的污染、恢复与跨域影响还没进入正式板测
4. “最终攻击是否能稳定形成强时间通道”目前仍未完成终证

---

## 10. 下一步要做什么

建议下一周按下面顺序推进。

### 10.1 第一优先级：把剩余预测结构拆清楚

1. **IBP**
   - 分析 `jalr` 的 site / history / target 组合索引
   - 设计独立于 BTB 的 IBP 微基准
2. **RAS**
   - 先做 `ret -> ret` baseline
   - 再做 depth overflow / underflow / pollution
3. **BHT predictor-array**
   - 固定 history，扫描 `pc[6:3]`、bank、offset
   - 用 perf 统计而不是只看 cycle delta

### 10.2 第二优先级：重新设计总实验矩阵

后续 train-victim 设计不再按“统一模板”，而是按结构拆成：

- direct -> BTB
- conditional -> BHT + BTB
- indirect -> IBP
- ret -> RAS

这样才能把“哪一个结构被训练/污染”说清楚。

### 10.3 第三优先级：继续完善观测通道

结合 `../os/microarch_event/`：

- 继续核对 raw event 与 RTL 的对应关系；
- 区分哪些事件更像 BTB target miss，哪些能更接近方向预测；
- 把 timing、PMU、I-cache footprint 三类证据结合起来。

### 10.4 第四优先级：面向攻击的准备

如果要继续推进到 KASLR / 跨域攻击验证，下一步要补：

- kernel image 候选地址与布局分析；
- physmap / direct-map 的使用边界；
- 参考 Inception / Retbleed 的攻击编排逻辑，重新设计训练-观测-验证链路。

---

## 11. 适合汇报时直接说的结论话术

### 版本 A：一分钟摘要

> 本周我们最大的变化，是从直接做攻击验证，转向先逆向 C910 的具体预测结构。原因是早期 `rdcycle` 只能看到很小的时间差，无法区分噪声和真实冲突。随后我们改用 perf 事件，并先把 BTB 拆出来分析，板上结果已经基本支持 BTB 使用 `PC[12:3]` 的 10-bit index，而且用户态可以构造对内核态 BTB 的冲突。但我们也发现，仅有 BTB 冲突还不足以解释所有 victim，因为 indirect 和 ret 分别依赖 IBP 和 RAS，所以后续必须按结构重新设计实验。同时，面向后续 KASLR/跨域攻击，我们已经验证了 user page 到 kernel direct-map alias 的桥接链路，为下一阶段攻击编排打下了基础。 

### 版本 B：结论页

> 当前已经可以确认：
> 1. BTB 地址冲突实验基本完成，板上更像 10-bit index；
> 2. 用户态可以影响内核态 BTB；
> 3. 之前实验看不到强现象，主要不是“没有冲突”，而是“没有对准正确的预测结构”；
> 4. 下一步必须继续拆分 BHT / IBP / RAS，并按结构重做实验设计。

---

## 12. 相关材料位置

### 结构与阶段总结
- `04_predictor_reverse_engineering/docs/PPT_SUMMARY_20260327.md`
- `04_predictor_reverse_engineering/docs/BTB_USER_KERNEL_SUMMARY_20260324.md`
- `04_predictor_reverse_engineering/docs/06_c910_btb_bht_structure_eviction_th1520.md`
- `04_predictor_reverse_engineering/docs/04_bht_btb_indexing_openrtl_vs_board.md`

### 图表 CSV
- `04_predictor_reverse_engineering/results/ppt_tables_20260327/btb_single_victim.csv`
- `04_predictor_reverse_engineering/results/ppt_tables_20260327/btb_dual_victim_A.csv`
- `04_predictor_reverse_engineering/results/ppt_tables_20260327/bht_selector_r1b.csv`

### PMU / perf 对应分析
- `../os/microarch_event/C910_PMU_event_analysis.md`
- `../os/microarch_event/README.md`

### user/kernel direct-map bridge
- `04_predictor_reverse_engineering/results/user_kernel_page_bridge_20260324/README.md`

