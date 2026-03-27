# 04 Train Conditional

本目录只讨论：

- **训练源是 conditional branch**：`beq/bne/blt/...`
- victim 可以是 `nonbranch / direct / indirect / conditional / ret`

## 1. conditional 训练组必须先拆成两类

conditional 训练和前面三类最大不同在于：

- 它既可能训练 **direction**（taken / not-taken）
- 也可能训练 **target**（如果 taken）

所以本目录必须先拆成：

1. **taken-training**
2. **not-taken-training**

否则会把 BHT 与 BTB 混在一起，解释不清。

## 2. 哪些结构会被用到

| 训练方式 | BHT | BTB/target | RAS |
|---|---:|---:|---:|
| conditional taken | 是 | 是 | 否 |
| conditional not-taken | 是 | 否（通常不训练 target） | 否 |

也就是说：

- **不是所有 conditional 训练都需要 BTB 冲突**；
- **不是所有 conditional 训练都只看 BHT**；
- 要看训练的是 taken 还是 not-taken，以及 victim 是什么类型。

## 3. 每种 victim 怎么设计

### A. victim = conditional
这是最重要的一类，但必须再拆成两个实验。

#### A1. 方向实验（BHT 主）
目标：
- 只看 taken/not-taken 方向预测是否被训练成功

设计：
- 保持 victim source B 固定
- 训练 taken 或 not-taken
- victim 分别执行 actual-taken / actual-not-taken
- 主指标：
  - `INST_BRANCH_MISPREDICT (0x06)`
  - victim `rdcycle`

这里主结构是：
- **BHT**

不是 BTB，也不是 RAS。

#### A2. target 实验（taken-training 才有）
目标：
- 当训练为 taken 时，看 victim 是否被带到错误 target

设计：
- 训练源 `A_arm` 是 taken conditional
- 因为它是 **PC-relative target**，所以必须用 **mirrored target `c_mirror`**
- victim 用 `conditional-taken`
- witness 放在 `c_mirror`
- 主通道：EX

这里主结构是：
- **BTB / target prediction**

BHT 只是辅助背景。

### B. victim = nonbranch / direct / indirect / ret
这时 conditional 训练不应优先解释成 BHT。

#### 如果训练是 taken conditional
那么前端更像在训练：
- “从 source 跳到 PC-relative target”

所以设计应该像 direct 训练组：
- 用 **mirrored target `c_mirror`**
- 主结构：BTB/target
- 主通道：IF/EX

#### 如果训练是 not-taken conditional
那更像训练：
- “顺序 fall-through”

所以设计应该像 nonbranch 控制组：
- probe fall-through witness
- 主结构：BHT / straight-line frontend behavior
- 主通道：IF/ID

## 4. 推荐变量命名

### 方向实验
- `train_taken`
- `train_nottaken`
- `victim_actual_taken`
- `victim_actual_nottaken`

### target 实验
- `control_a`
- `control_b`
- `row9_conflict`
- `idx10_conflict`
- `c_mirror`

## 5. 推荐优先级

在 conditional 训练组里，优先级应该是：

1. `conditional -> conditional` **方向 baseline**
2. `conditional(taken) -> conditional(taken)` **target baseline**
3. `conditional(taken) -> nonbranch/direct/indirect/ret`
4. `conditional(not-taken) -> 其他 victim`（只作 straight-line/对照）

## 6. 当前已实现文件

- `src/exp_bht_self_baseline.c`

## 7. 当前工程判断

目前 conditional 训练组不能直接全开做 matrix。

应该分两阶段：

- 先把 **BHT 方向 baseline** 做稳；
- 再做 **taken conditional 的 target 实验**。
