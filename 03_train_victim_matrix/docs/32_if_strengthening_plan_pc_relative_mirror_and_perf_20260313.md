# 32 IF 侧增强：matrix 加 perf 辅证 + PC-relative 镜像 C' 实验（2026-03-13）

## 1. 这一步做了什么

本轮没有进入 EX。  
只在 **IF 侧** 做了两件事：

1. 给现有 `nonbranch_train_if_runtime.c` 补了 **perf 辅证**
2. 新增了一个更接近 Phantom 论文 Figure-5A 的 **PC-relative 镜像 C' 实验**

---

## 2. matrix 的 perf 辅证

### 2.1 改动位置

- `src/nonbranch_train_if_runtime.c`

### 2.2 新增内容

现在所有走这个 runtime 的 IF 实验，除了原来的 `rdtime delta`，还会额外输出：

- `cpu_cycles`
- `instructions`
- `branches`
- `branch_misses`
- `l1i_read_access`
- `l1i_read_miss`

### 2.3 输出形式

pretty 输出新增：

- `[Perf Corroboration]`

CSV 输出新增：

- `perf_case,...`

现有汇总脚本 `summarize_branch_icache_trace.py` 已经能自动汇总这些 `perf_case` 行，不需要再改 summary 逻辑。

### 2.4 这一步的目的

不是用 perf 直接替代 `rdtime`，而是增加一个**辅助判据**：

- 如果 `rdtime` 显示 attack 更快，
- 同时 `l1i_read_miss` 也下降，
- 那么这个 case 的可信度会比只看时间更高。

---

## 3. 新增的镜像 C' 二进制

### 3.1 文件

- `src/exp_pc_relative_mirror_if_matrix.c`

### 3.2 作用

这个二进制只覆盖：

- `train_direct`
- `train_conditional`

因为这两类训练语义都是 **PC-relative**。  
因此 probe 不应该继续看“训练侧 target”，而应该看：

> **C'：相对 victim source B 拥有与 A->C 相同位移的镜像目标**

### 3.3 覆盖的 victim

- `victim_nonbranch`
- `victim_direct`
- `victim_indirect`
- `victim_conditional`
- `victim_ret`

一共是：

- `2 x 5 = 10` 个 case

支持：

```bash
./bin/exp_pc_relative_mirror_if_matrix --list
./bin/exp_pc_relative_mirror_if_matrix --case train_direct__victim_nonbranch
./bin/exp_pc_relative_mirror_if_matrix --case train_conditional__victim_ret
```

### 3.4 为什么说它比旧 matrix 更 paper-faithful

旧 `exp_full_train_victim_if_matrix.c` 中：

- `train_direct`
- `train_conditional`

仍然是 probe training-side target。  
这更像是“粗筛”，而不是论文里的 Figure-5A。

新二进制里：

- 训练侧 A->C 是 PC-relative
- victim 侧 B->C' 也被强制做成相同位移

所以它更接近论文：

```text
A -> C
B -> C'

并满足：
(C - A) == (C' - B)
```

---

## 4. 地址验证结果

本地交叉编译后，用 `nm -n` 验证了关键地址：

```text
000000000001203c train_direct_source_pc_mirror
0000000000013000 train_direct_target_pc_mirror
000000000001403c train_conditional_source_pc_mirror
0000000000015000 train_conditional_target_pc_mirror

000000000001603c victim_nonbranch_source_pc_mirror
0000000000017000 victim_nonbranch_mirror_target_pc_mirror

000000000001803c victim_direct_source_pc_mirror
0000000000019000 victim_direct_mirror_target_pc_mirror

000000000001a03c victim_indirect_source_pc_mirror
000000000001b000 victim_indirect_mirror_target_pc_mirror

000000000001c03c victim_conditional_source_pc_mirror
000000000001d000 victim_conditional_mirror_target_pc_mirror

000000000001e03c victim_ret_source_pc_mirror
000000000001f000 victim_ret_mirror_target_pc_mirror
```

可以直接看出：

- 所有 source 都落在 `...03c`，即 **offset 60**
- 所有 mirror target 都落在下一页开头 `...000`
- 因此：
  - `A->C = 0x3000 - 0x203c = 4036`
  - `B->C' = 0x7000 - 0x603c = 4036`
  - 其它 victim 也同理

这说明镜像位移已经按设计成立。

---

## 5. 新增脚本

- `scripts/run_pc_relative_mirror_if_case.sh`

作用：

- 编译 `exp_pc_relative_mirror_if_matrix`
- 部署到板子
- 连跑多轮
- 拉回 `pretty + csv`
- 自动生成 summary

默认输出目录：

- `results/pc_relative_mirror_if_20260313/`

---

## 6. 现在的实验分层

### 层 1：粗筛

- `exp_full_train_victim_if_matrix`

作用：

- 全 `5 x 5` 组合快速筛一遍
- 现在已带 perf 辅证

### 层 2：加强版 IF 检查

- `exp_pc_relative_mirror_if_matrix`

作用：

- 专门验证 PC-relative 训练语义
- 使用镜像 `C'`
- 更接近论文 Figure-5A

---

## 7. 下一步顺序

在不做 EX 的前提下，建议按这个顺序继续：

1. **先跑新 binary 的 direct/conditional 镜像 case**
2. 看：
   - `delta_median`
   - `l1i_read_access`
   - `l1i_read_miss`
3. 如果镜像 case 比旧 coarse matrix 更稳定，
   - 再决定是否把 mirrored 设计并入更大的筛选框架
4. 如果镜像 case 仍然不稳，
   - 再考虑是否值得继续往 ID 侧推进
