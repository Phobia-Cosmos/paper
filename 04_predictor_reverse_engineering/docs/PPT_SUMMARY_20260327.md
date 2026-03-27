# TH1520 / C910 预测结构逆向：阶段性汇报摘要（2026-03-27）

## 1. 一页摘要

### 当前阶段最核心的三点结论

1. **BTB 地址冲突模式已经基本确认**：板上行为更像 **10-bit index (`PC[12:3]`)**，而不是纯 9-bit row。
2. **用户态可以构造对内核态 BTB 的冲突/干扰**：用户态与内核态之间存在可构造的 BTB source 冲突。
3. **仅有 BTB 地址冲突还不足以稳定形成强观测通道**：不同 victim 指令类型依赖的前端预测结构不同，后续必须分别分析 **IBP / RAS / BHT**，并按结构重设计实验。

---

## 2. 项目目标与当前判断

### 总目标

- 面向 TH1520 / C910，逆向 IFU 相关预测结构：
  - **BTB**
  - **BHT**
  - **IBP / indirect target predictor**
  - **RAS**
- 最终服务于：
  - 前端短窗口观测
  - Phantom / 错误前端取指类实验
  - 用户态 / 内核态跨域影响评估

### 当前最新判断

- 早期实验已经表明：**单纯“做出 BTB 地址冲突” ≠ 一定能直接看到强前端时间通道**。
- 更合理的理解是：
  - `direct` / `jal` 更偏 **BTB/target**
  - `conditional` 需要 **BHT + BTB**
  - `indirect` 需要 **IBP / indirect target**
  - `ret` 需要 **RAS**
- 因此下一阶段不能再把不同指令类型混为一个统一实验模型，而要按结构拆开做。

---

## 3. 已完成工作总览

| 模块 | 当前状态 | 已有结论 | 备注 |
|---|---|---|---|
| BTB RTL 分析 | 已完成 | OpenRTL 主线支持 `PC[12:3]` 10-bit index | 仍保留 9-bit row 歧义作对照 |
| BTB 用户态冲突实验 | 已完成 | 板上行为更像 10-bit index | 已有 refined conflict test |
| BTB eviction / replacement 探测 | 已完成 v1 | 能构造 exact conflict / control / row9 | replacement 还可继续精化 |
| 用户态 -> 内核态 BTB 干扰 | 已完成 | 可以构造，且板上已观测到影响 | dual-victim 证据更强 |
| BHT RTL 分析 | 已完成 | selector = PC-only；predict-array = GHR-driven | 已分清 selector / predictor |
| BHT selector 板测 | 部分完成 | `128-step` 比 `64-step` 更符合 selector 冲突 | 用 perf raw event 证据更强 |
| BHT predictor 板测 | 进行中 | 现有 `same pc[6:3] + fixed GHR` 假设不成立 | 需要重新扫描 |
| IBP 结构分析 | 已完成 RTL / 设计层 | path + history XOR 索引假设 | 板测结论尚未定型 |
| RAS 结构分析 | 已完成设计层 | ret 必须按 call/ret 对来做 | 尚无正式 baseline 结果 |

---

## 4. BTB：RTL 侧核心结论

### OpenC910 RTL 可直接读出的 BTB 规则

- `pcgen_btb_index[9:0] = pc[12:3]`
- `branch_index[9:0] = pc[12:3]`
- `branch_tag[9:0] = {pc[19:13], pc[2:0]}`

### 实验上最重要的推断

- L1 BTB 更像：
  - **同 slot**
  - **同 index**
  - **不同 tag**
  - 即可发生直接覆盖 / 冲突
- 64B 对齐 stub 下：
  - 若 10-bit index 成立，冲突周期 ≈ **128 stubs**
  - 若仅有效 9-bit row，则冲突周期 ≈ **64 stubs**

---

## 5. BTB：板上已得到的主要结论

### 5.1 用户态内部 BTB 冲突

**最符合实验的经验映射**：

> `BTB index ≈ PC[12:3]`

即：

> **更像 10-bit index，而不是纯 9-bit row。**

### 5.2 用户态是否可影响内核态 BTB

结论：

> **可以，且已经在板上观测到明显影响。**

### 5.3 单 victim kernel probe（k=8, samples=2000, reps=20）

| 模式 | cycles / probe |
|---|---:|
| self | 1959.567 |
| control | 2031.914 |
| row9 | 2008.918 |
| exact | 2032.716 |

关键差值：

- `exact - self = +73.149 cycles/probe`（20/20 为正）
- `exact - row9 = +23.798 cycles/probe`（13/20 为正）

### 5.4 Two-victim stronger test

两个 kernel victim：
- same `row9`
- different `idx10`
- same branch offset
- same `low3`

query 结果：
- victim A: `pc=0xffffffff050d2010`, `idx10=0x002`, `row9=0x002`
- victim B: `pc=0xffffffff050d3010`, `idx10=0x202`, `row9=0x002`
- `delta = 0x1000`

`k=8, samples=2000, reps=20`：

#### victim A
| 模式 | cycles / probe |
|---|---:|
| self | 1888.438 |
| control | 1916.598 |
| exactB(peer) | 1959.995 |
| exactA(self-exact) | 2024.858 |

- `exactA - exactB = +64.863`（20/20 为正）

#### victim B
| 模式 | cycles / probe |
|---|---:|
| self | 1891.092 |
| control | 1908.240 |
| exactA(peer) | 1978.207 |
| exactB(self-exact) | 1983.101 |

- `exactB - exactA = +4.894`（12/20 为正）

### 5.5 BTB 阶段性结论

- **BTB exact 冲突模式已基本确认**。
- **用户态和内核态之间的 BTB 冲突可以构造**。
- 板上外部行为仍更支持：
  - **10-bit index**
  - 而不是纯 `row9` 模型。

---

## 6. 为什么“BTB 冲突做出来了”，但前端观测通道仍不明显？

### 当前阶段最重要的新认识

> **地址冲突本身不是终点。**

还必须匹配：

- 指令类型
- 参与的预测结构
- 对应 witness / probe 目标
- 对应的观测通道（IF / ID / EX / perf）

### 例子

| 指令类型 | 主要结构 | 不能只靠什么 |
|---|---|---|
| direct (`jal`) | BTB / target | 不能只靠 BHT |
| conditional taken | BHT + BTB | 不能只靠 BTB 地址冲突 |
| indirect (`jalr`) | IBP / BTB | 不能只拿 direct 的 mirrored 逻辑硬套 |
| ret | RAS | 不能把它直接当普通 BTB victim |

### 当前判断

> 当前实验设计精细度还不够，尚不能稳定捕捉“真正的前端时间通道”。

原因不是“没有冲突”，而是：

> **没有把 victim 对应的预测结构和观测通道对准。**

---

## 7. BHT：RTL 侧当前结论

### BHT 不是单一结构，而是两层

| 子结构 | 组织 | 作用 | 索引特征 |
|---|---|---|---|
| selector array | `128 x 16` | 选择 taken-bank / nt-bank | **PC-only** |
| predict array | `1024 x 64` | 2-bit direction counters | **GHR 主导 + PC 低位参与** |
| GHR | 22 bit | 全局历史 | predictor 上下文 |

### selector array
- row ≈ `pc[12:6]`
- slot ≈ `pc[5:3]`
- 是 **PC-only direct-mapped** 结构

### predict array
- row ≈ `GHR hash`
- offset ≈ `pc[6:3] ^ ghr_low`
- bank 由 selector 选择

### 直接实验含义

- **selector**：可以做纯 PC 冲突组
- **predictor**：不能简单说成“纯 PC eviction set”
  - 必须固定 history / bank / offset

---

## 8. BHT：板上当前结论

### 8.1 为什么要改用 perf raw event

- 单次 `rdcycle` 差值很小，难以区分噪声与真实影响。
- 改用板上 `perf stat` 外挂 workload 的方式，读取 raw event：
  - `r1b:u` = `branch_direction_misprediction`
  - `r1c:u` = `branch_direction_prediction`
  - `r6:u` = `inst_branch_mispredict`
  - `r7:u` = `inst_branch`

### 8.2 selector：64 vs 128（关键结果）

#### step=64
| 组别 | `r1b` |
|---|---:|
| control | 24.7k / 26.6k |
| alias | 24.4k / 26.2k |

> 差异很小，不支持明显 selector alias。

#### step=128
| 组别 | `r1b` |
|---|---:|
| control | 25.8k / 34.0k / 26.6k |
| alias | 536.9k / 547.4k / 542.5k |

> alias 相比 control 放大约 **18x~20x**，且复现稳定。

### 8.3 BHT selector 阶段性结论

> **BHT selector 更像 128-stub 周期，而不是 64-stub 周期。**

也即：

> 当前更支持 **10-bit / `PC[12:3]` 风格的 selector 冲突模型**。

### 8.4 predictor 当前状态

当前尝试：
- fixed GHR
- `same pc[6:3]`
- alias_step = 4

perf 结果显示：
- control 比 alias 的 `r1b` 还高
- 即当前 predictor alias 假设并不成立

### 8.5 BHT 阶段性结论

- **selector 已经有板上强证据**；
- **predict-array 还没有得到正确冲突构造**；
- 后续必须以 `r1b` 为主评分函数继续自动扫描。

---

## 9. IBP / RAS：当前状态

### 9.1 IBP

#### 已知 RTL 方向
- IBP / ind_btb 更像：
  - **path + history XOR 索引**
- 不是纯 PC-only 结构

#### 当前状态
- 已有结构分析与脚手架程序
- 但还没有形成稳定的板上最终结论

#### 当前工程判断

> **IBP 是下一阶段优先级最高的对象之一。**

因为：
- indirect victim 最可能形成更长窗口；
- direct 的 BTB 结论不能直接迁移到 indirect。

### 9.2 RAS

#### 已知设计判断
- ret 必须按 **真实 call/ret 对** 来训练
- 不能把裸 `ret` 直接当普通 BTB victim

#### 当前状态
- 已完成实验设计层拆分
- 尚无正式 `ret -> ret` baseline 结果

#### 当前工程判断

> **RAS 需要先补 baseline，再考虑 ret -> 其它 victim。**

---

## 10. 目前最稳妥的总体结论（适合放在汇报首页）

### 结论 A：BTB 部分
- BTB 地址冲突模式已经基本确认；
- 板上行为大概率更像 **10-bit index (`PC[12:3]`)**；
- 用户态和内核态之间可以构造 BTB 冲突。

### 结论 B：BHT 部分
- BHT 必须拆成 **selector** 和 **predict-array** 分开研究；
- selector 已经出现板上强证据，支持 **128-step** 冲突；
- predictor 仍未逆向完成。

### 结论 C：方法论部分
- **“找到地址冲突”并不等于“得到强时间通道”。**
- 真正关键的是：
  - 结构匹配
  - victim 类型匹配
  - witness / probe 目标匹配
  - 通道匹配（timing / perf / IF / EX）

---

## 11. 下一阶段工作计划

### P1：IBP
- 固定 site / target / history
- 扫描 alias 关系
- 找 indirect victim 的稳定目标预测冲突

### P2：BHT predict-array
- 以 `r1b` 为主评分函数
- 自动扫描：
  - history pattern
  - branch offset class
  - `pc[6:3]`
  - alias candidate
- 找真正的 fixed-GHR predictor conflict set

### P3：RAS baseline
- 先做 `ret -> ret`
- 先验证 depth match / mismatch
- 再考虑 ret -> conditional / indirect

### P4：重新设计最终实验
- 不再把所有 victim 混成一个统一 BTB 实验
- 而是按 victim 类型分结构设计：
  - direct -> BTB
  - conditional -> BHT + BTB
  - indirect -> IBP
  - ret -> RAS

---

## 12. 建议的 PPT 页结构（可直接照搬）

### 第 1 页：研究目标
- TH1520 / C910 前端预测结构逆向
- 目标：BTB / BHT / IBP / RAS

### 第 2 页：核心问题
- 为什么“做出了 BTB 冲突”仍看不到强观测通道？
- 因为不同 victim 依赖的预测结构不同

### 第 3 页：方法路线图
- RTL 结构分析
- 用户态微基准
- 用户/内核跨域验证
- perf raw event 验证

### 第 4 页：BTB RTL 结论
- `index ≈ PC[12:3]`
- `tag ≈ {pc[19:13], pc[2:0]}`
- 10-bit vs 9-bit row 假设

### 第 5 页：BTB 板上结果
- 单 victim + dual-victim 表格
- 强调 10-bit 支持

### 第 6 页：用户态 -> 内核态 BTB 冲突
- same-process / kernel-probe / dual-victim
- 结论：可以构造跨域冲突

### 第 7 页：当前问题
- BTB 冲突已构造成功，但通道仍弱
- 原因：结构未对齐

### 第 8 页：BHT 结构拆分
- selector vs predict-array
- 为什么不能再把 BHT 当成“单一 eviction set”

### 第 9 页：BHT perf 结果
- `r1b` 柱状图：
  - selector64 control vs alias
  - selector128 control vs alias
- 强调：selector128 有强证据

### 第 10 页：阶段性结论
- BTB：完成
- BHT selector：部分完成
- BHT predictor：未完成
- IBP / RAS：下一阶段重点

### 第 11 页：下一阶段计划
- IBP
- BHT predictor scan
- RAS baseline
- 重构最终 Phantom-like 实验

---

## 13. 可直接放进 PPT 的图表数据

### 图表 A：BTB single-victim
| 模式 | cycles/probe |
|---|---:|
| self | 1959.567 |
| control | 2031.914 |
| row9 | 2008.918 |
| exact | 2032.716 |

### 图表 B：BTB dual-victim A
| 模式 | cycles/probe |
|---|---:|
| self | 1888.438 |
| control | 1916.598 |
| exactB(peer) | 1959.995 |
| exactA(self-exact) | 2024.858 |

### 图表 C：BHT selector `r1b`
| 实验 | control | alias |
|---|---:|---:|
| selector step=64 | ~24k–26k | ~24k–26k |
| selector step=128 | ~26k–34k | ~537k–547k |

### 图表 D：结构状态总表
| 结构 | 是否已有冲突构造 | 是否已有强证据 | 当前结论 |
|---|---:|---:|---|
| BTB | 是 | 是 | 10-bit index 更可信 |
| BHT selector | 是 | 是 | 128-step 更可信 |
| BHT predictor | 部分 | 否 | 仍需扫描 |
| IBP | 部分 | 否 | 下一步重点 |
| RAS | 否 | 否 | 先做 baseline |

