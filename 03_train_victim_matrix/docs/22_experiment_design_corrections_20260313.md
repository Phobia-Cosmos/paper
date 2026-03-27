# 22 Experiment Design Corrections (2026-03-13)

## Why This Note Exists

在处理代码里的 review 问题之后，需要明确一件事：

**当前 stage-03 的 IF matrix 设计可以用于 screening，但它本身存在方法学问题，不能直接拿来证明 Phantom 在 C910 上成立。**

下面把目前已经确认的问题和修正方向写清楚。

## Problem 1: control 设计不对

当前大多数 case 的 control 是：
- `do_training = 0`

也就是“完全不训练”。

这会把两类效应混在一起：

1. 预测器状态是否真的被训练改变
2. 仅仅因为前面多执行了一段控制流代码，带来的历史/功耗/前端负载变化

### Correct design

应该改成 **negative training control**：

- positive: 使用会与 victim 冲突的 training source
- negative: 使用同类型、同长度、同执行成本，但**不与 victim 冲突**的 training source

也就是说，后续不应再用“无训练”作为主 control。

## Problem 2: direct / conditional 分支的 probe 位置不够 paper-faithful

当前 unified matrix 里采用的是简化规则：

- train direct -> probe training direct target
- train conditional -> probe training conditional target

这只是 screening 近似，不是论文 Figure 5A 的严格做法。

### Correct design

对于 **PC-relative branch**（direct / conditional），应该构造：

- training: `A -> C`
- victim: `B`
- probe: `C'`

并满足：

- `distance(A, C) == distance(B, C')`

这样 probe 的才是“训练语义套用到 victim source 后得到的预测目标”，而不是训练时原来的 `C`。

这个问题会直接影响我们对 direct / conditional 类 case 的解释。

## Problem 3: IF-only I-cache timing 不能区分 transient fetch 与 frontend prefetch

只看 I-cache timing，最多只能说明：

- 某段指令字节更可能进入了 I-cache

但这不能严格证明：

- 它真的被 frontend 当成 branch target 拉进了 pipeline

因为还有可能只是：

- spatial locality
- frontend prefetch
- 其它普通取指副作用

### Correct design

IF 通道只能保留为最弱筛查通道。

如果要真正证明 Phantom，更应该往下做：

1. decode 观测
2. execute 观测

也就是：
- IF 只能提名候选
- ID / EX 才能真正加证据强度

## Problem 4: 当前 summary mean 非常容易被单轮长尾污染

这个问题已经在实际数据里反复出现：

- 单轮里 `p50/p90` 很正常
- 但 `control_mean` 或 `attack_mean` 会被少数极端样本拉爆
- 最后 `delta_avg` 看起来非常显著，但其实是假的

### Correct design

后续的主判据应改成：

1. round-median delta
2. round-median p50 delta
3. round-median p90 delta
4. trimmed mean / median-of-means
5. 最后才看 plain mean

也就是说，plain mean 不应该再作为排序第一依据。

## Problem 5: 当前 unified matrix 仍然是“语义筛查器”，不是最终攻击布局

目前 matrix 的优点是：
- 组合全
- 布局统一
- 能快速找到值得继续测的类型组合

但它不是最终攻击级设计，因为它还缺少：

- 非冲突 negative control
- direct/conditional 的 mirrored `C'`
- 更强观测通道
- cross-privilege / BTB index 精确控制

所以正确定位应该是：

- **matrix = coarse screening**
- **candidate-specific experiment = real validation**

## What We Should Keep

当前 matrix 仍然有价值，因为它已经帮我们把范围缩小了。

在 predictor on/off 之后，最值得保留的只有：

1. `train_conditional__victim_conditional`
2. `train_ret__victim_conditional`（很弱的备选）

其余组合暂时不值得继续消耗时间。

## Corrected Next Step

后续实验不应该继续“把全部 25 组用同一种 IF 脚手架反复加样本”。

更合理的顺序是：

### Step 1: 只保留 1~2 个候选

主候选：
- `train_conditional__victim_conditional`

备选：
- `train_ret__victim_conditional`

### Step 2: 为候选重写 case-specific 布局

至少做到：

- positive / negative training 一对一
- source PC 低位严格匹配/不匹配
- 对 direct / conditional 使用 mirrored `C'`

### Step 3: 改判据

主看：
- round-median delta
- p50/p90 差

不再用 plain mean 直接下结论。

### Step 4: 尽快转向更强通道

优先顺序：

1. decode channel
2. execute channel

如果 IF-only case-specific 实验依然不稳，就应该停止继续在 IF 上消耗时间。

## Impact On Current Code Organization

基于这次复核，代码层面做了两个整理：

1. `exp_full_train_victim_if_matrix.c` 内的 review 问题已经全部改成解释性注释
2. 早期的 single-case nonbranch binaries 已归档，不再默认编译：
   - `archive/legacy_nonbranch_train_branch_victims/`

这能减少 review 面积，也避免把已经被 matrix 覆盖的旧脚手架继续当主路径维护。
