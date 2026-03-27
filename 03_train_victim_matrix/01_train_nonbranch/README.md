# 01 Train Nonbranch

本目录只讨论：

- **训练源是非分支指令**（例如 `addi`）
- victim 可以是 `nonbranch / direct / indirect / conditional / ret`

## 1. 这组实验的本质

`nonbranch` 训练与 `direct / indirect / conditional / ret` 最大的不同是：

- 它**不会稳定、明确地写入 BTB / BHT / RAS**；
- 因此它不适合作为“真实预测结构被训练成功”的主路径；
- 它更像是：
  - straight-line speculation / phantom 的探针；
  - 或者“前端把 victim 当成非分支、直接顺序取后续块”的负/弱控制组。

所以本目录实验的意义是：

1. 验证是否存在“把 victim 当作非分支”的前端短窗口；
2. 验证 dead fall-through witness 是否会被 fetch / decode / execute；
3. 给真实 branch training（direct/indirect/conditional/ret）提供对照基线。

## 2. 这组实验主要依赖什么结构

### 不依赖的主结构

- **不是**标准 BTB 训练主线
- **不是**标准 BHT 训练主线
- **不是**标准 RAS 训练主线

### 可以测试的东西

- victim 本身是否会复用已有 stale frontend state
- 前端是否在 decode 前把 victim 当作“继续顺序执行”
- dead fall-through 是否进入 IF / ID / EX

因此，这一组如果使用 `control_a / control_b / row9_conflict / idx10_conflict`，含义也应当弱解释：

- 它们不是“nonbranch 训练出了 BTB/BHT/RAS”
- 而是“victim source 地址不同，是否影响前端对 dead fall-through 的短暂取指/译码/执行”

## 3. 每种 victim 怎么设计

| victim | 设计重点 | 是否用 BTB/BHT/RAS 冲突作为主解释 | 推荐通道 |
|---|---|---:|---|
| nonbranch | 几乎没意义，只是顺序执行 | 否 | 不建议单做 |
| direct | 看 victim 是否被当成 nonbranch，顺序进入 fall-through | 否 | IF -> ID -> EX |
| indirect | 看 victim 是否被当成 nonbranch，忽略 jalr 语义 | 否 | IF -> ID -> EX |
| conditional | **最高优先级**。看 taken branch 是否被当成顺序直落 | 否（BHT 不是主解释） | **EX 主、IF/ID 辅** |
| ret | 看 ret 是否被当成顺序流 | 否（RAS 不是主解释） | IF/ID 主，EX 次 |

## 4. 推荐 witness 与通道

### IF
- witness：`addi` block
- 含义：dead fall-through 是否被 fetch 到 I-cache

### ID
- witness：`fence` block
- 含义：dead fall-through 是否进入 decode

### EX
- witness：单条 load + reload probe
- 含义：dead fall-through 是否真正执行到 EX

当前工程判断：

- 这组实验不适合当主攻击入口；
- 只适合当：
  - 对照组；
  - 或 conditional victim 的早期弱候选筛选。

## 5. 当前已实现文件

- `src/exp_nb_victim_if.c`
- `src/exp_nb_victim_id.c`
- `src/exp_nb_victim_ex.c`
- `src/exp_nb_victim_if_alias.c`
- `src/exp_nb_victim_id_alias.c`
- `src/exp_nb_victim_ex_alias.c`

## 6. 命名约定

- `control_a` / `control_b`：两个非 alias 控制组
- `row9_conflict`：与 victim 同 `PC[11:3]`
- `idx10_conflict`：与 victim 同 `PC[12:3]`
- `victim_source_b`：victim 的源指令
- `fallthrough_witness_f`：死路径的顺序执行块
