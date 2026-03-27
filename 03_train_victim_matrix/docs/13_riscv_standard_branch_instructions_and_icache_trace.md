# RISC-V 标准分支/跳转指令与本轮 I-Cache 训练实验

Date: 2026-03-07

## 1. 只看标准指令时，RISC-V 控制流指令有哪些

标准 RV64I/RV32I 中与控制流直接相关的分支/跳转指令只有 8 条：

### 条件分支（直接、PC-relative）
- `BEQ`
- `BNE`
- `BLT`
- `BGE`
- `BLTU`
- `BGEU`

特点：
- 条件成立才跳转
- 目标地址由 `PC + immediate` 得到
- 属于“直接分支 + 条件分支”

### 无条件跳转（直接）
- `JAL`

特点：
- 一定跳转
- 目标地址由 `PC + immediate` 得到
- 属于“直接分支 + 无条件分支”

### 无条件跳转（间接）
- `JALR`

特点：
- 一定跳转
- 目标地址由 `rs1 + immediate` 得到
- 属于“间接分支 + 无条件分支”

## 2. 直接/间接、条件/无条件的区别

### 直接分支
目标地址编码在指令立即数里，执行前就由当前 PC 和立即数决定。

对应标准指令：
- `BEQ/BNE/BLT/BGE/BLTU/BGEU`
- `JAL`

### 间接分支
目标地址来自寄存器值，运行时才知道。

对应标准指令：
- `JALR`

### 条件分支
是否跳转取决于比较结果。

对应标准指令：
- `BEQ/BNE/BLT/BGE/BLTU/BGEU`

### 无条件分支
一定发生控制流转移。

对应标准指令：
- `JAL`
- `JALR`

## 3. 常见使用方式

- 函数调用：`jal ra, func`
- 函数指针/虚调用：`jalr ra, 0(a0)`
- 函数返回：汇编里常写 `ret`，实际编码通常是 `jalr x0, 0(ra)`
- if/else、循环：`BEQ/BNE/BLT/...`

## 4. 为什么本轮实验先选 `BNE` 和 `JALR`

不做 BTB 索引逆向时，最容易做“训练 -> victim -> probe target”的是：

- `BNE`：同一个分支源 PC，只改“取/不取”的历史
- `JALR`：同一个分支源 PC，只改寄存器目标

而 `JAL` 的目标编码在指令里。若不做跨 PC alias 或自修改代码，就很难做出“同类 direct jump 的训练目标和 victim 目标不一致”的最小实验。因此本轮把 `JAL` 保留为分类说明，真正的 I-Cache 痕迹实验先用 `BNE` 和 `JALR` 做。

## 5. 本轮新增实验

- 程序：`03_train_victim_matrix/src/exp_branch_icache_trace_ab.c`
- 运行脚本：`03_train_victim_matrix/scripts/run_branch_icache_trace_current.sh`
- 汇总脚本：`03_train_victim_matrix/scripts/summarize_branch_icache_trace.py`
- 对比脚本：`03_train_victim_matrix/scripts/compare_branch_icache_trace.py`

## 6. 实验原理

### 条件分支实验
- 训练：同一个 `bne` 分支源反复走 taken，目标为 `cond_probe_target`
- victim：同一个 `bne` 分支源执行一次 not-taken
- probe：测 `cond_probe_target` 首次执行延迟

若 attack 比 control 更快，说明虽然 victim 架构上没跳到 probe target，但训练留下的预测状态让 probe target 在 victim 阶段被取指/译码，从而变热。

### 间接分支实验
- 训练：同一个 `jalr` 分支源反复跳到 `indirect_probe_target`
- victim：同一个 `jalr` 分支源执行一次，真实目标改为 `indirect_safe_target`
- probe：测 `indirect_probe_target` 首次执行延迟

若 attack 比 control 更快，则说明训练过的 `jalr` 目标在 victim 阶段留下了 I-cache 痕迹。

## 7. 地址是否可知

可以。

本轮程序专门做了两件事：
- 关键分支源和 target 用汇编标签显式定义
- 二进制按 `-fno-pie -no-pie` 构建，使代码地址在同一镜像上保持稳定

程序运行时还会打印：
- `cond_site`
- `cond_probe_target`
- `cond_safe_target`
- `indirect_site`
- `indirect_probe_target`
- `indirect_safe_target`

以及它们各自的：
- 虚拟地址
- I-cache set index
- packet index
- line offset
