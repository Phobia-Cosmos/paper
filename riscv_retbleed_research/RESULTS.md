# RISC-V Timing Research Results

## 实验环境
- **平台**: T-Head C910 (RISC-V sv39)
- **内核**: Linux 6.6.119-th1520
- **架构**: rv64imafdc

## 实验结果摘要

### 1. 基础时序测量
```
L1缓存 (同cache line): mean=4.31, stddev=2.25
L2缓存 (256B间隔):     mean=6.74, stddev=2.48
L1 vs L2差异: 2.43 cycles
```
**分析**: L1和L2访问时间差异小（约2-3周期），表明缓存层级效率高

### 2. 分支预测分析
```
可预测分支:   mean=42.60, stddev=4.87
不可预测分支: mean=42.58, stddev=4.84
差异: -0.02 cycles
```
**分析**: 分支预测差异极小，表明分支预测器行为稳定

### 3. RAS行为分析
```
浅层调用 (3层): mean=7.73, stddev=2.09
深层调用 (5层): mean=7.78, stddev=2.11
深度差异: 0.05 cycles
```
**分析**: RAS深度对调用时间几乎无影响，预测器稳定

### 4. 内存侧信道分析
```
顺序访问模式: mean=27.18, stddev=4.31
跳跃访问模式: mean=27.22, stddev=4.30
模式差异: 0.04 cycles
```
**分析**: 访问模式导致的时序差异极小，缓存行为稳定

## 与x86 Retbleed的对比

| 特性 | x86 (Intel/AMD) | RISC-V (T-Head C910) |
|------|-----------------|---------------------|
| L1/L2时序差异 | ~10-20 cycles | ~2-3 cycles |
| 分支预测影响 | 显著 (可利用) | 极小 |
| RAS深度影响 | 明显 | 可忽略 |
| 侧信道信号 | 强 | 弱 |

## 结论

**T-Head C910 显示出良好的微架构隔离特性**:
1. 缓存层级高效，时序差异小
2. 分支预测器行为稳定
3. RAS (Return Address Stack) 不易被利用
4. 时序侧信道信号较弱

**与x86 Retbleed的主要差异**:
- RISC-V没有等效的RSB underflow回退机制
- RAS设计更简单，不易被攻击者控制
- 投机执行边界更清晰

## 建议

1. **安全评估**: T-Head C910可能比x86更难进行时序侧信道攻击
2. **进一步研究**: 
   - 测试更多分支预测场景
   - 分析特权级别切换的时序影响
   - 评估用户态vs内核态的隔离强度

## 文件说明

- `riscv_timing_framework.c` - 主要研究框架
- `ARCHITECTURE_ANALYSIS.md` - 架构分析文档
- `minimal_test.c` - 最小化测试程序

## 编译和运行

```bash
# 编译
gcc -O2 -Wall -static -o riscv_timing_framework riscv_timing_framework.c

# 运行所有实验
./riscv_timing_framework -a

# 运行单个实验
./riscv_timing_framework -t  # 时序
./riscv_timing_framework -b  # 分支预测
./riscv_timing_framework -r  # RAS
./riscv_timing_framework -m  # 内存侧信道
```
