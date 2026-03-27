# 02 Train Direct

本目录只讨论：

- **训练源是 direct branch**：`jal x0, target`
- victim 可以是 `nonbranch / direct / indirect / conditional / ret`

## 1. 这组实验的本质

`direct` 训练的核心语义是：

- 训练源是**无条件、PC-relative target**；
- 它会训练 target predictor / BTB 类状态；
- 但**不会**训练 BHT（没有方向二义性）；
- 也**不会**训练 RAS。

因此，这一组的主解释永远是：

- **BTB / target prediction source conflict**

不是 BHT，也不是 RAS。

## 2. 这组实验依赖什么结构

| 结构 | 是否主用 | 说明 |
|---|---:|---|
| BTB / target prediction | 是 | direct branch 的主结构 |
| BHT | 否 | direct branch 没有 taken/not-taken 二义性 |
| RAS | 否 | 不是 return |

## 3. 这组设计最关键的点：必须用 mirrored target

因为 `jal` 的训练语义是 **PC-relative target**。

如果训练源是：

- `A_arm -> C_arm`

victim 是：

- `B -> T`

那么 victim 若错误复用 direct 训练语义，前端看到的不是原训练 target `C_arm`，而是：

- `C_mirror = B + (C_arm - A_arm)`

所以 direct 训练组的 probe 原则是：

- **probe mirrored target `c_mirror`**
- **不是 probe 原训练 target `c_arm`**

这是 direct 组和 indirect 组最大的区别。

## 4. 每种 victim 怎么设计

| victim | 设计重点 | 主要结构 | 推荐通道 |
|---|---|---|---|
| nonbranch | 看 nonbranch 是否被误当成 direct branch 跳向 `c_mirror` | BTB | IF/ID 主 |
| direct | **BTB baseline**。最标准 direct->direct 同语义训练 | BTB | IF 先，EX 次 |
| indirect | 看 jalr victim 是否暂时被误当成 direct | BTB | IF/EX |
| conditional-taken | **高优先级**。看 conditional victim 是否短暂走到 `c_mirror` | BTB | **EX 主、IF 辅** |
| ret | 低优先级。看 ret victim 是否被误当成 direct | BTB | IF/EX |

## 5. 推荐 arm 设计

统一使用：

- `neg`
- `control_a`
- `control_b`
- `row9_conflict`
- `idx10_conflict`
- `pos`

### 解释
- `control_a / control_b`：不同 `idx10`、不同 `row9`
- `row9_conflict`：同 `PC[11:3]`
- `idx10_conflict`：同 `PC[12:3]`
- `pos`：直接架构执行 victim-side witness

## 6. 推荐观测通道

### IF
- victim-side `c_mirror` 上放 `addi` block
- probe `c_mirror` 的 I-cache

### EX
- victim-side `c_mirror` 上放单条 load
- probe `probe_line` reload

### ID
- 只在 IF/EX 已经出现方向性结果后再补
- victim-side `c_mirror` 上放 `fence` block

## 7. 当前已实现文件

- `src/exp_direct_alias_followup_if.c`
- `src/exp_pc_relative_mirror_if_matrix.c`
- `src/exp_branch_icache_trace_ab.c`

## 8. 当前工程优先级

在 direct 训练组中，最应该先做的是：

1. `direct -> direct` BTB baseline
2. `direct -> conditional-taken -> EX`
3. `direct -> nonbranch -> IF/ID`
