# 03 Train Victim Matrix

本目录现在按**训练指令类型**拆成 5 个目录：

- `01_train_nonbranch/`
- `02_train_direct/`
- `03_train_indirect/`
- `04_train_conditional/`
- `05_train_ret/`

这样做的原因是：

- 不同训练指令依赖的预测结构不同；
- 不同 train/victim 组合的 witness、probe target、观测通道也不同；
- 不能再用一个大 matrix 把 BTB / BHT / RAS / straight-line frontend 混在一起解释。

## 1. 不是每一组都用同一种冲突构造

### nonbranch 训练
- **不**应解释成“标准 BTB/BHT/RAS 训练成功”
- 更像 straight-line / phantom / 控制组

### direct 训练
- 主结构：**BTB / target prediction**
- probe 规则：**mirrored target `c_mirror`**

### indirect 训练
- 主结构：**BTB / indirect-target prediction**
- probe 规则：**共同绝对 target `c_target`**

### conditional 训练
- 必须拆成：
  - **taken-training**：BTB + BHT
  - **not-taken-training**：BHT / fall-through

### ret 训练
- 主结构：**RAS**
- 第一优先是 `ret -> ret` baseline
- 不是上来就按 BTB 去做

## 2. 推荐统一变量命名

### 对 BTB/target 型实验
- `control_a`
- `control_b`
- `row9_conflict`
- `idx10_conflict`
- `victim_source_b`
- `c_target` 或 `c_mirror`

### 对 BHT 型实验
- `train_taken`
- `train_nottaken`
- `victim_actual_taken`
- `victim_actual_nottaken`

### 对 RAS 型实验
- `return_site_control_a`
- `return_site_control_b`
- `depth_match`
- `depth_mismatch`
- `ras_match`
- `ras_mismatch`

## 3. 关于“前端 decode 时间/难度”的工程判断

这里要分清两件事：

1. **纯 decode 分类难度**
2. **错误推测能持续多久（窗口大小）**

这两者不是一回事。

### 3.1 纯 decode 分类难度

对于 RV64I 标准 32-bit 指令，纯 decode 阶段的差异通常**不会大到决定性**。

原因：
- 指令长度都是固定 32-bit；
- opcode/funct3/funct7 分类是固定硬连线逻辑；
- `ret` 在编码上本质也是 `jalr x0, x1, 0`，不是一种“全新解码器”。

所以如果只谈“decoder 把它认出来要多久”，更合理的工程判断是：

- **差异存在，但不会像 x86 那样大**；
- 不能只凭“谁 decode 更慢”来决定实验优先级。

### 3.2 更关键的是：架构语义何时能被后端确认

这才真正影响错误推测窗口大小。

按**更可能形成较长窗口**排序，当前更合理的工程估计是：

- `indirect ≈ ret > conditional > direct > nonbranch`

解释如下：

#### nonbranch
- 没有 branch 语义
- 前端若误把它当 branch，多半是 very short phantom
- 通常最弱

#### direct (`jal`)
- target 位移就在指令里
- branch 类型也简单
- 后续纠正通常比较快

#### conditional (`beq/bne/...`)
- target 位移在指令里
- 但 taken/not-taken 要结合寄存器比较结果
- 比 direct 更可能留下窗口

#### indirect (`jalr`)
- target 依赖寄存器值
- 如果前端先用了预测 target，真正 resolve 往往更晚
- 是更有希望形成窗口的类型

#### ret
- decode 本身未必比 `jalr` 更慢
- 但预测依赖 RAS / return-site 状态
- 一旦出错，窗口与状态机复杂度都更高

## 4. 因此实验优先级不应按“谁 decode 慢”排，而应按“谁更依赖预测结构”排

推荐优先级：

1. `indirect` 训练组
2. `direct` / `conditional(taken)` 训练组
3. `ret` 训练组（先补 ret->ret baseline）
4. `nonbranch` 训练组只作对照

## 5. 现有 mixed files 的位置

当前根目录 `src/` 里仍保留旧的 mixed-matrix / shared-helper 文件，主要是为了：

- 不破坏现有构建；
- 方便复用已有 runtime；
- 逐步迁移，而不是一次性打断整个实验流程。

后续新实验应优先按这 5 个训练目录来组织和命名。
