# 03 Train Indirect

本目录只讨论：

- **训练源是 indirect branch**：`jalr x0, t0, 0`
- victim 可以是 `nonbranch / direct / indirect / conditional / ret`

## 1. 这组实验的本质

`indirect` 训练的核心语义是：

- 训练源是**无条件、寄存器给出绝对 target**；
- 它训练的是 target predictor / BTB / indirect-target 路径；
- 不训练 BHT；
- 不训练 RAS。

因此，这一组的主解释是：

- **BTB / indirect-target predictor source conflict**

## 2. 为什么这组最干净

和 direct 训练相比，indirect 训练不需要 mirrored target。

原因：

- `jalr` 训练语义是“跳到寄存器里给出的绝对地址 `C`”
- 如果 victim 错误复用这种训练，前端会直接把 victim 送到 `C`

所以 indirect 训练组的 probe 原则是：

- **所有 arm 训练都跳到同一个共同 witness target `c_target`**
- victim 若出错，也 probe 这个 `c_target`

这比 direct 组更容易解释。

## 3. 这组实验依赖什么结构

| 结构 | 是否主用 | 说明 |
|---|---:|---|
| BTB / target prediction | 是 | source alias 的主路径 |
| indirect target predictor | 是 | 如果 C910 区分 indirect target，这里会参与 |
| BHT | 否 | jalr 没有 taken/not-taken 二义性 |
| RAS | 否 | 不是 ret |

## 4. 每种 victim 怎么设计

| victim | 设计重点 | 主要结构 | 推荐通道 |
|---|---|---|---|
| nonbranch | 看 nonbranch 是否被误当成 indirect 跳向 `c_target` | BTB/IBP | IF/ID |
| direct | 看 direct victim 是否短暂去 `c_target` | BTB/IBP | IF/EX |
| indirect | **最干净的 baseline** | BTB/IBP | IF 先、EX 次 |
| conditional-taken | **当前最高优先级** | BTB/IBP | **EX 主、IF 辅** |
| ret | 低优先级，和 RAS 语义容易混 | BTB/IBP | EX 主 |

## 5. 推荐 arm 设计

统一使用：

- `neg`
- `control_a`
- `control_b`
- `row9_conflict`
- `idx10_conflict`
- `pos`

### 解释
- `control_a / control_b`：两个非 alias 噪声控制组
- `row9_conflict`：只同低 9-bit row
- `idx10_conflict`：同完整 10-bit source index
- `pos`：直接执行 `c_target`

## 6. 推荐观测通道

### EX（主通道）
- 在 `c_target` 放单条 load
- 每轮 flush `probe_line`
- 统计：
  - `median_reload`
  - `hit_rate`
  - `control_a - idx10_conflict`
  - `control_b - idx10_conflict`
  - `row9_conflict - idx10_conflict`

### IF（辅通道）
- 在 `c_target` 放 addi block
- probe I-cache

### ID（最后补）
- 在 `c_target` 放 fence block
- 看 `INST_SYNC`

## 7. 当前已实现文件

- `src/exp_indirect_alias_followup_if.c`
- `src/exp_indirect_alias_followup_ex_fr.c`
- `src/exp_indirect_self_if_baseline.c`
- `src/exp_indirect_self_ex_baseline.c`
- `src/exp_indirect_alias_ex_baseline.c`

## 8. 当前工程判断

当前最值得继续推进的是：

1. `indirect -> conditional-taken -> EX`
2. `indirect -> indirect` baseline（只作为 sanity check）

而不是继续在 self-source IF 上反复拉长参数。
