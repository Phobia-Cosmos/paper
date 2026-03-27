# exp_full_train_victim_if_matrix 汇编导出说明

## 文件

### 1. 全量反汇编

- `exp_full_train_victim_if_matrix.full.objdump.txt`

这是整个 ELF 的完整 `objdump -d` 输出，包含：

- 程序入口
- 我们自己写的 matrix 代码
- runtime 框架代码
- 编译器生成的辅助代码
- libc/PLT 相关调用点

如果你要看“整个程序的汇编代码”，直接看这个文件。

### 2. 符号表

- `exp_full_train_victim_if_matrix.symbols.txt`

按地址排序的符号表，用来快速定位：

- 哪些 label 是训练/受害/probe 片段
- 哪些函数是 runtime 框架

### 3. 关键切片

- `exp_full_train_victim_if_matrix.key_slices.objdump.txt`

这里只抽了最重要的函数和 label，便于 review。

---

## 怎么区分“框架代码”和“训练/受害代码”

## A. 训练 / victim / probe 代码（真正做微架构动作的 payload）

这些都来自：

- `src/exp_full_train_victim_if_matrix.c`

典型 symbol：

### training snippets
- `train_nonbranch_source_matrix`
- `train_direct_source_matrix`
- `train_direct_target_matrix`
- `train_indirect_entry_matrix`
- `train_indirect_source_matrix`
- `train_indirect_target_matrix`
- `train_conditional_source_matrix`
- `train_conditional_target_matrix`
- `train_ret_entry_matrix`
- `train_ret_source_matrix`
- `train_ret_return_site_matrix`
- `train_ret_probe_entry_matrix`

### victim snippets
- `victim_nonbranch_source_matrix`
- `victim_nonbranch_fallthrough_matrix`
- `victim_direct_source_matrix`
- `victim_direct_fallthrough_matrix`
- `victim_direct_target_matrix`
- `victim_indirect_entry_matrix`
- `victim_indirect_source_matrix`
- `victim_indirect_fallthrough_matrix`
- `victim_indirect_target_matrix`
- `victim_conditional_source_matrix`
- `victim_conditional_fallthrough_matrix`
- `victim_conditional_target_matrix`
- `victim_ret_source_matrix`
- `victim_ret_fallthrough_matrix`

这些 label 才是我们真正关心的“source 指令”和“probe 区域”。

---

## B. 框架代码（负责跑实验，不是 payload 本身）

这些主要来自：

- `src/nonbranch_train_if_runtime.c`

关键函数：

- `nonbranch_train_if_run`
  - 总入口，解析参数，初始化 timer / perf / cache_ops
- `run_warmup`
  - 先做预热
- `run_once`
  - 一次实验核心流程：
    1. 可选 training
    2. prepare_icache
    3. 执行 victim
    4. `fence rw,rw`
    5. timing probe
- `collect_case`
  - 收集 timing 样本，交替跑 control / attack
- `collect_perf_case`
  - 收集 perf corroboration
- `print_pretty`
  - 打印 pretty 结果
- `print_csv`
  - 打印 csv 结果

以及：

- `build_desc`
- `case_from_name`
- `main`

这些来自：

- `src/exp_full_train_victim_if_matrix.c`

它们只负责把 `train_x + victim_y` 这对组合拼成一个 case 描述符，然后交给 runtime 执行。

---

## 实际执行顺序

以 `train_direct__victim_indirect` 为例：

1. `main`
2. `case_from_name`
3. `build_desc`
4. `nonbranch_train_if_run`
5. `run_warmup`
6. `collect_case`
7. 在 `collect_case` 里反复调用 `run_once`

而 `run_once` 内部的顺序是：

### control 路径（do_training=0）
- 不做 train
- prepare icache
- 执行 victim
- probe training-side target

### attack 路径（do_training=1）
- 重复执行 training source `train_reps` 次
- prepare icache
- 执行 victim
- probe training-side target

因此当前 full IF matrix 的 `delta(c-a)` 本质上是在比较：

- `victim only` 后 probe 的耗时
- `training + victim` 后 probe 的耗时

