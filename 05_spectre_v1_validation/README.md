# 05 Spectre v1 Validation

本目录用于验证 **Spectre v1 原语** 是否能在当前 C910 开发板上跑通。

## 当前策略

优先做一个 **IF-side fixed-target demo**：

- victim 是标准的 `if (x < size)` 边界检查；
- 训练阶段用 in-bounds `x=0` 把分支偏向 taken；
- 攻击阶段用 out-of-bounds `x=64`；
- 在攻击前把 `array1_size` 从 D-cache 中冲掉，延后条件解析；
- 观测通道不用 D-cache，而是 **I-cache timing**：
  - 先把目标代码块从 I-cache 中冲掉；
  - 运行 victim(OOB)；
  - 再测量目标代码块执行时间。

如果攻击组比对照组更快，说明 OOB victim 触发了 **Spectre-v1 风格的瞬态取指/执行**。

## 为什么先做 IF-side

开发板当前：

- `rdcycle` 在用户态不可直接使用；
- 2023SP 参考仓库里的 `spectre/spectre.c` 虽然能运行，但基于 `rdtime` 的经典 Flush+Reload 字节泄露在当前板子上没有稳定恢复出秘密字节；
- I-cache timing 在我们之前的 C910 实验里更稳定，因此先确认固定目标原语。

## 文件

- `src/exp_spectre_v1_if_demo.c`：当前主验证程序
- `docs/01_reference_code_analysis_and_first_results_20260314.md`：参考代码分析与当前实测结果
- `docs/02_perf_mmap_rdcycle_retest_20260314.md`：使用 `perf+mmap+rdcycle` 重新测试 SP 参考代码、以及我们的 Spectre 代码
- `results/`：本阶段运行结果与摘要

## 构建

```bash
make CC=riscv64-linux-gnu-gcc
```
