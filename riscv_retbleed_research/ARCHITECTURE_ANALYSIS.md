# RISC-V Retbleed研究框架

## 1. 攻击原理分析 (x86 vs RISC-V)

### 1.1 x86 Retbleed攻击核心

```
x86 Retbleed 利用条件:
├── 1. Return Stack Buffer (RSB) 预测
│   ├── RET指令使用RSB进行预测
│   ├── RSB底部填充(underflow)时，回退到BHB
│   └── 攻击者可以"污染"预测器
│
├── 2. Branch History Buffer (BHB)
│   ├── 记录分支历史(条件跳转+返回)
│   └── RSB underflow时使用BHB预测返回目标
│
├── 3. Spectre/gadget泄漏
│   ├── 投机执行期间访问内核数据
│   └── 通过侧信道(缓存/时序)泄漏
```

### 1.2 RISC-V架构差异

```
RISC-V 分支预测组件:
├── Return Address Stack (RAS)
│   ├── 硬件实现的返回地址栈
│   ├── CALL指令: push返回地址到RAS
│   ├── RET指令: pop RAS进行预测
│   └── 深度通常8-16项
│
├── Branch Target Buffer (BTB)
│   ├── 存储分支目标地址
│   ├── 用于条件/无条件跳转预测
│   └── 可能与RAS交互
│
├── Tournament Predictor (可选)
│   ├── 全局历史+局部历史的混合预测器
│   └── 在高性能核心中更常见
```

### 1.3 关键差异总结

| 特性 | x86 (Intel/AMD) | RISC-V (T-Head C910) |
|------|-----------------|---------------------|
| 返回预测 | RSB + BHB级联 | 纯RAS |
| BHB等效物 | 有(复杂历史机制) | 无/不同 |
| 预测器污染 | 攻击者可控 | 可能性较低 |
| speculative执行 | 深度流水线 | 深度流水线 |
| 隔离机制 | SMEP/SMAP | PMP (Physical Memory Protection) |

## 2. T-Head C910特性分析

```
T-Head C910 微架构:
├── 流水线: 11级超标量
├── 分支预测: 2K entry BTB, 8 entry RAS (示例)
├── 缓存: L1I 32KB, L1D 32KB, L2 1MB
├── ISA: rv64imafdc + 扩展
└── 投机执行: 支持，但机制不同

注意: T-Head是商业核心，文档有限
     具体预测器行为需要实验确定
```

## 3. 研究框架

### 3.1 核心问题

```
研究问题:
1. RISC-V RAS是否可以被"污染"?
   - 实验: 大量错误的RET/CALL模式
   - 观察: 预测准确率变化

2. speculative执行是否泄漏信息?
   - 实验: 设计gadget测试时序差异
   - 工具: Cache side channel (Flush+Reload变体)

3. 是否有类似Retbleed的 gadget?
   - 分析: 内核代码中的返回指令模式
   - 条件: 投机执行期间有特权数据访问
```

### 3.2 时序测量框架

```c
// RISC-V时序测量基础框架
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// 获取cycles的两种方法
#if defined(__riscv)
// 方法1: 使用rdcycle CSR (需要特权模式或用户态读)
static inline unsigned long get_cycles(void) {
    unsigned long cycles;
    asm volatile ("rdcycle %0" : "=r" (cycles));
    return cycles;
}

// 方法2: 使用mtime (always available in user space on Linux)
static inline unsigned long get_mtime(void) {
    unsigned long mtime_lo;
    asm volatile ("csrr %0, time" : "=r" (mtime_lo));
    return mtime_lo;
}
#else
// x86 fallback
static inline unsigned long get_cycles(void) {
    unsigned long lo, hi;
    asm volatile ("rdtsc" : "=a" (lo), "=d" (hi));
    return (hi << 32) | lo;
}
#endif

// 多次测量取平均以减少噪声
#define MEASURE_ITERATIONS 100

static double measure_access_time(volatile void *ptr) {
    unsigned long start, end;
    double total = 0;
    
    for (int i = 0; i < MEASURE_ITERATIONS; i++) {
        start = get_cycles();
        // 防止编译器优化
        asm volatile("" : : "r" (ptr) : "memory");
        end = get_cycles();
        total += (end - start);
    }
    
    return total / MEASURE_ITERATIONS;
}
```

### 3.3 RISC-V内存屏障

```c
// RISC-V内存屏障
#if defined(__riscv)
    // Fence指令
    #define mb()       asm volatile("fence" ::: "memory")
    #define rmb()      asm volatile("fence r,r" ::: "memory")
    #define wmb()      asm volatile("fence w,w" ::: "memory")
    #define mb_serial() asm volatile("fence iorw,iorw" ::: "memory")
    
    // 不需要lfence/rfence，RISC-V模型更简单
    // 但可以使用fence io,io序列化I/O
#else
    // x86版本
    #define mb()       asm volatile("mfence" ::: "memory")
    #define rmb()      asm volatile("lfence" ::: "memory")
    #define wmb()      asm volatile("sfence" ::: "memory")
#endif
```

### 3.4 缓存侧信道框架

```c
// Flush+Reload 框架 (需要适配RISC-V缓存层级)
#if defined(__riscv)
// RISC-V没有标准化的cacheflush syscall
// 需要使用Linux perf_event或特定系统调用
#include <sys/mman.h>

// 替代方案: 使用membarrier或手动cache维护
// 注意: RISC-V的缓存管理比x86更复杂
// 某些实现可能不支持用户态cache操作

static void flush_cache(void *ptr, size_t size) {
    // RISC-V标准指令集没有用户态cache flush
    // 需要特定于实现的指令或系统调用
    // 例如: SiFive使用cflush.d.l1
    // T-Head可能有类似扩展
    
    // 临时方案: 使用非临时存储使数据失效
    // 但这不保证从缓存中移除
    asm volatile("fence" ::: "memory");
}

#else
// x86版本
static void flush_cache(void *ptr) {
    asm volatile("clflushopt (%0)" :: "r" (ptr));
}
#endif
```

## 4. 理论攻击可行性分析

### 4.1 攻击面分析

```
可能的攻击向量:
1. RAS Underflow攻击
   └─ 条件: RAS有界且可以overflow/underflow
      └─ 实验: 测试RET预测失败率
      
2. BTB注入攻击
   └─ 条件: BTB可被用户态代码填充
      └─ 实验: 测量分支预测错误延迟
      
3. Speculative Load攻击
   └─ 条件: 投机执行访问非法地址后回滚
      └─ 实验: 使用eBPF或JIT测试

4. Timing Side Channel
   └─ 条件: 不同内存访问模式有可测量的时间差
      └─ 实验: 测量L1/L2/主存访问时间
```

### 4.2 防御机制

```
RISC-V安全特性:
├── Physical Memory Protection (PMP)
│   └── 限制物理内存访问权限
│
├── Sv39/Sv48 Virtual Memory
│   └── 隔离用户态和内核态
│
├── U-mode vs M-mode
│   └── 特权级别分离
│
└── 未来: RISC-V privilege spec更新
    └── 可能包含speculation barriers
```

### 4.3 与x86的关键差异

```
攻击难点:
1. 没有等效的RSB underflow回退机制
   - x86: RSB empty → BHB
   - RISC-V: RAS empty → 可能直接预测失败

2. 内核代码结构不同
   - RISC-V内核使用标准的函数调用约定
   - 没有x86的复杂ret教学gadget

3. 工具链差异
   - 难以在内核中搜索gadget
   - 需要QEMU或真实硬件进行实验

4. T-Head特定扩展未知
   - C910是商业核心
   - 行为可能与标准RISC-V不同
```

## 5. 实验设计建议

### 5.1 基础实验

```c
// 实验1: 测量RAS行为
// 假设: 连续RET在RAS为空时会变慢

#define EXP_ITERATIONS 10000

void experiment_ras_behavior(void) {
    unsigned long times[EXP_ITERATIONS];
    
    for (int i = 0; i < EXP_ITERATIONS; i++) {
        // 方法A: 正常调用模式
        // func() → return
        
        // 方法B: 大量连续RET
        // (模拟RAS underflow)
        
        // 记录每次的周期数
    }
    
    // 分析时间差异
}

// 实验2: 测量分支预测影响
void experiment_branch_prediction(void) {
    // 创建可预测和不可预测的分支模式
    // 测量时间差异
}

// 实验3: 缓存侧信道检测
void experiment_cache_side_channel(void) {
    // 测量不同地址的访问时间
    // 检测是否可以通过时序区分访问模式
}
```

### 5.2 进阶实验

```
高级研究问题:
1. 是否可以训练BTB指向任意地址?
   - 需要在内核上下文中测试
   - 可能需要特权提升
   
2. speculative执行是否会在分支错误预测后继续?
   - 使用硬件性能计数器测量
   - 比较正确和错误预测的执行时间

3. RISC-V的fence指令是否真的序列化执行?
   - 测试fence前后的指令重排
   - 确认内存模型行为
```

## 6. 工具和资源

### 6.1 编译和运行

```bash
# 编译RISC-V研究代码
riscv64-linux-gnu-gcc -O2 -o research_bin research.c

# 在QEMU中运行 (如果无硬件)
qemu-riscv64 ./research_bin

# 在真实硬件上运行
scp research_bin hotspot-riscv:
ssh hotspot-riscv ./research_bin
```

### 6.2 性能分析

```bash
# Linux perf (RISC-V支持有限)
perf stat ./research_bin
perf record ./research_bin
perf report

# 获取硬件事件
cat /proc/interrupts
cat /proc/stat
```

### 6.3 参考资料

```
学术论文:
- Retbleed: Arbitrary Speculative Code Execution with Return Instructions (2022)
- Spectre Attacks: Exploiting Speculative Execution (2018)
- Meltdown: Reading Kernel Memory from User Space (2018)

RISC-V文档:
- RISC-V Unprivileged ISA Specification
- RISC-V Privileged Architecture Specification
- T-Head C910 Documentation (厂商特定)

安全建议:
- RISC-V固件安全指南
- Linux kernel RISC-V memory management
```

## 7. 结论

```
核心结论:
1. x86 Retbleed不能直接移植到RISC-V
   - 架构差异太大
   - 攻击前提假设不成立

2. RISC-V可能有不同的侧信道风险
   - 需要独立的安全研究
   - T-Head C910可能有特定漏洞

3. 研究价值:
   - 理解不同架构的安全模型
   - 评估RISC-V作为安全平台的适用性
   - 为RISC-V安全加固提供依据

建议研究方向:
- 评估RISC-V的speculation barrier机制
- 分析T-Head特定扩展的安全影响
- 开发RISC-V专用的侧信道检测工具
```
