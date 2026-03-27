# C910 内存子系统与分支预测器详解

## 目录

1. [缓存系统概述](#1-缓存系统概述)
2. [L1 I-Cache](#2-l1-i-cache)
3. [L1 D-Cache](#3-l1-d-cache)
4. [L2 Cache](#4-l2-cache)
5. [TLB](#5-tlb)
6. [分支预测器](#6-分支预测器)
7. [Return Address Predictor (RAS)](#7-return-address-predictor-ras)
8. [间接分支预测器](#8-间接分支预测器)
9. [其他优化结构](#9-其他优化结构)
10. [指令速查表](#10-指令速查表)

---

## 1. 缓存系统概述

### 1.1 多级缓存架构

```
┌─────────────────────────────────────────────────────────────┐
│                         C910 Core 0                          │
│  ┌─────────────┐         ┌─────────────┐                    │
│  │  L1 I-Cache │         │  L1 D-Cache │                   │
│  │    64KB     │         │    64KB     │                   │
│  │  2-way      │         │  2-way      │                   │
│  │  64B line   │         │  64B line   │                   │
│  └─────────────┘         └─────────────┘                    │
│         │                        │                          │
│         └────────┬───────────────┘                          │
│                  │                                            │
│           ┌─────▼─────┐                                       │
│           │    L2    │  (Core 0 和 Core 1 共享)              │
│           │   1MB    │                                       │
│           │  16-way  │                                       │
│           └──────────┘                                       │
└─────────────────────────────────────────────────────────────┘
                         │
                         │ (多个核心共享)
                         ▼
                   DDR Memory
```

### 1.2 缓存特性对比

| 特性 | L1 I-Cache | L1 D-Cache | L2 Cache |
|------|------------|------------|----------|
| **大小** | 64 KB | 64 KB | 1 MB |
| **相联度** | 2-way | 2-way | 16-way |
| **行大小** | 64 B | 64 B | 64 B |
| **索引方式** | VIPT | PIPT | PIPT |
| **写策略** | - | Write-back | Write-back |
| **数据宽度** | 128 bit | 128 bit (读) / 256 bit (写) | 64 B |

---

## 2. L1 I-Cache

### 2.1 概述

L1 I-Cache（指令缓存）负责存储即将执行的指令。

**主要特性：**
- 容量：64 KB
- 行大小：64 字节
- 结构：2路组相联
- 索引方式：VIPT（Virtually Indexed, Physically Tagged）
- 替换策略：FIFO（先进先出）
- 数据访问宽度：128 位

### 2.2 VIPT 简介

VIPT = Virtually Indexed, Physically Tagged

```
虚拟地址                    物理地址
┌──────────┬─────┐        ┌──────────┬─────┐
│   VPN    │offset│  ──▶  │   PPN    │offset│
└──────────┴─────┘        └──────────┴─────┘
    │                         │
    └────┬────┘                │
         │                    │
         ▼                    ▼
   Index (用于             Tag (用于
   查找缓存组)             验证匹配)
```

**优势：**
- 虚拟地址索引可以在 TLB 查询前进行
- 物理地址标签确保了正确的地址匹配

### 2.3 Way Prediction（路预测）

C910 I-Cache 采用 2 路组相联结构。为了降低功耗，实现了路预测功能。

**工作原理：**
- 当路预测信息有效时，CPU 只访问预测的路
- 禁用无效数据路的访问，节省功耗

**类型：**
1. **顺序访问**：基于上一次访问的路命中信息预测当前访问的路
2. **跳转访问**：分支指令的目标缓存线路预测信息与跳转目标地址一起获取

**控制指令：**
```asm
# 启用 I-Cache 路预测
csrr  t0, mhint      # 读取 mhint 寄存器
ori   t0, t0, 0x1    # 设置 IWPE 位
csrw  mhint, t0      # 写入 mhint 寄存器
```

### 2.4 Loop Acceleration Buffer（循环加速缓冲）

C910 提供 32 字节的循环加速缓冲区，用于处理程序中的大量短循环。

**工作原理：**
1. 检测短循环指令序列
2. 将其加载到循环加速缓冲区
3. 后续指令 fetch 请求命中缓冲区时，直接从缓冲区获取指令和跳转目标地址
4. 禁用 I-Cache、BHT 和分支目标预测器的访问

**优势：**
- 减少指令获取的动态功耗

**控制指令：**
```asm
# 启用短循环加速
csrr  t0, mhint      # 读取 mhint 寄存器
ori   t0, t0, 0x2    # 设置 LPE 位
csrw  mhint, t0      # 写入 mhint 寄存器
```

### 2.5 I-Cache 指令

| 指令 | 功能 |
|------|------|
| `ICACHE.IALL` | 无效 I-Cache 中所有页表条目 |
| `ICACHE.IALLS` | 通过广播无效 I-Cache 中所有页表条目 |
| `ICACHE.IPA` | 无效指定物理地址匹配的 I-Cache 条目 |
| `ICACHE.IVA` | 无效指定虚拟地址匹配的 I-Cache 条目 |

**使用示例：**
```c
// 在 C 中调用缓存指令
__asm__ volatile("icache.iall");
__asm__ volatile("icache.ipa %0" : : "r"(phys_addr));
```

---

## 3. L1 D-Cache

### 3.1 概述

L1 D-Cache（数据缓存）负责存储处理器访问的数据。

**主要特性：**
- 容量：64 KB
- 行大小：64 字节
- 结构：2路组相联
- 索引方式：PIPT（Physically Indexed, Physically Tagged）
- 读数据宽度：128 位（支持字节、半字、字、双字、四字访问）
- 写数据宽度：256 位
- 替换策略：FIFO

### 3.2 写策略

**Write-back with Write-allocate：**
- 写入时先存到缓存行
- 只有当缓存行被替换时才写回主存

**Write-back with Write-no-allocate：**
- 写入时直接写主存
- 不分配缓存行

### 3.3 缓存一致性

**MESI 协议：**

| 状态 | 含义 |
|------|------|
| **M** (Modified) | 缓存行仅在此缓存中，且已被修改（UniqueDirty） |
| **E** (Exclusive) | 缓存行仅在此缓存中，且未被修改（UniqueClean） |
| **S** (Shared) | 缓存行可能在多个缓存中，且未被修改（ShareClean） |
| **I** (Invalid) | 缓存行不在此缓存中（Invalid） |

### 3.4 独占访问

C910 支持独占访问指令：`LR`（Load Reserved）和 `SC`（Store Conditional）。

**工作原理：**
```asm
# 原子操作示例：原子递增
1:  lr.d    t0, (a0)      # 加载并保留地址
    addi    t0, t0, 1      # 递增
    sc.d    t1, t0, (a0)  # 条件存储
    bnez    t1, 1b        # 如果失败，重试
```

**监视器：**
- **本地监视器**：位于 L1 D-Cache，用于可缓存页的独占访问
- **全局监视器**：位于 L2 Cache，用于不可缓存页的独占访问

### 3.5 D-Cache 指令

| 指令 | 功能 |
|------|------|
| `DCACHE.CALL` | 清除 D-Cache 中所有脏页表条目 |
| `DCACHE.CIALL` | 清除并无效 D-Cache 中所有脏页表条目 |
| `DCACHE.CIPA` | 清除指定物理地址匹配的 D-Cache 条目并无效 |
| `DCACHE.CVA` | 清除指定虚拟地址匹配的 D-Cache 条目 |
| `DCACHE.CIALL` | 清除并无效所有 D-Cache 条目 |
| `DCACHE.IALL` | 无效 D-Cache 中所有页表条目 |
| `DCACHE.IVA` | 无效指定虚拟地址匹配的 D-Cache 条目 |
| `DCACHE.IPA` | 无效指定物理地址匹配的 D-Cache 条目 |

---

## 4. L2 Cache

### 4.1 概述

L2 Cache 是 C910 的最后一级缓存，由两个核心共享。

**主要特性：**
- 容量：1 MB
- 行大小：64 字节
- 结构：16路组相联
- 索引方式：PIPT
- 写策略：Write-back（支持 write-allocate 和 write-no-allocate）
- 替换策略：FIFO
- 包含关系：对 D-Cache 严格包含，对 I-Cache 非严格包含

### 4.2 MOESI 协议

C910MP 使用 MOESI 协议维护 L2 Cache 的一致性：

| 状态 | 含义 |
|------|------|
| **M** (Modified) | 缓存行仅在此缓存中，已修改（UniqueDirty） |
| **O** (Owned) | 缓存行可能在多个缓存中，已修改（ShareDirty） |
| **E** (Exclusive) | 缓存行仅在此缓存中，未修改（UniqueClean） |
| **S** (Shared) | 缓存行可能在多个缓存中，未修改（ShareClean） |
| **I** (Invalid) | 缓存行不在此缓存中（Invalid） |

### 4.3 RAM 延迟配置

L2 Cache 支持可编程的 RAM 延迟配置：

**Tag RAM：**
| 配置项 | 选项 | 默认值 |
|--------|------|--------|
| L2 TAG setup | 0: 0 周期, 1: 1 周期 | 0 周期 |
| L2 TAG latency | 000: 1 周期, 001-011: 2-4 周期, 1xx: 5 周期 | 1 周期 |

**Data RAM：**
| 配置项 | 选项 | 默认值 |
|--------|------|--------|
| L2 DATA setup | 0: 0 周期, 1: 1 周期 | 0 周期 |
| L2 DATA latency | 000: 1 周期, 001-111: 2-8 周期 | 1 周期 |

### 4.4 L2 Cache 指令

| 指令 | 功能 |
|------|------|
| `L2CACHE.CALL` | 清除 L2 Cache 中所有脏页表条目 |
| `L2CACHE.CIALL` | 清除并无效 L2 Cache 中所有脏页表条目 |
| `L2CACHE.IALL` | 无效 L2 Cache 中所有页表条目 |

---

## 5. TLB

### 5.1 概述

TLB（Translation Lookaside Buffer）是页表的缓存，用于虚拟地址到物理地址的快速转换。

### 5.2 C910 TLB 特性

- **支持 SV39 虚拟内存**（39 位虚拟地址）
- **两级 TLB 结构**：
  - 第一级：16 项全相联
  - 第二级：512 项 4 路组相联

### 5.3 TLB 指令

| 指令 | 功能 |
|------|------|
| `SFENCE.VMA` | 刷新 TLB 中的所有条目 |
| `TLB.INVALIDATE` | 无效特定 TLB 条目 |

**使用示例：**
```asm
# 刷新所有 TLB 条目
sfence.vma zero, zero

# 刷新指定地址的 TLB 条目
sfence.vma a0, zero
```

### 5.4 TLB 预取

L2 Cache 支持 TLB 预取，一次只能预取一个条目，预取范围是 4KB 页表。

---

## 6. 分支预测器

### 6.1 分支预测概述

C910 的指令获取单元（IFU）包含多种分支预测结构：

```
┌─────────────────────────────────────────────────────────────┐
│                        IFU                                  │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐      │
│  │   BHT       │  │ Branch Target│  │    RAS      │      │
│  │ (64KB)      │  │  Predictor   │  │  (12-entry) │      │
│  │  条件分支   │  │  (1KB)       │  │  返回地址   │      │
│  └──────────────┘  └──────────────┘  └──────────────┘      │
│         │                 │                 │                │
│         └────────┬────────┴────────┬────────┘                │
│                  ▼                                    │
│         ┌────────────────┐                              │
│         │  Bi-Mode       │                              │
│         │  Predictor     │                              │
│         └────────────────┘                              │
└─────────────────────────────────────────────────────────────┘
```

### 6.2 Branch History Table (BHT)

**功能：** 预测条件分支指令的跳转方向

**特性：**
- 大小：64 KB
- 预测器类型：Bi-Mode（双模式预测器）
- 每周期可预测一个分支结果

**支持的指令：**
- `BEQ`, `BNE`
- `BLT`, `BLTU`, `BGE`, `BGEU`
- `C.BEQZ`, `C.BNEZ`

**Bi-Mode 预测器结构：**
- 包含预测器和选择器
- 预测器分为跳转和非跳转预测器
- 基于分支历史信息实时维护
- 使用分支历史信息和当前分支指令地址索引

---

## 7. Return Address Predictor (RAS)

### 7.1 概述

RAS（返回地址预测器）用于快速准确地预测函数调用结束时的返回地址。

**关键特性：**
- **深度：最多 12 层嵌套函数调用**
- 超过 12 层时：会发生目标地址预测错误

### 7.2 工作原理

```
┌─────────────────────────────────────────┐
│            Function Call                │
│                                         │
│   JAL  ra, func   ──▶  Push 返回地址   │
│                                         │
└─────────────────────────────────────────┘
                    │
                    ▼
┌─────────────────────────────────────────┐
│           RAS (12-entry)                │
│                                         │
│   [addr1]  ──▶ Top                     │
│   [addr2]                              │
│   [addr3]                              │
│   ...                                  │
└─────────────────────────────────────────┘
                    │
                    ▼
┌─────────────────────────────────────────┐
│           Function Return               │
│                                         │
│   RET  ──▶  Pop 返回地址               │
│                                         │
└─────────────────────────────────────────┘
```

### 7.3 指令特性表

| rd | rs1 | rs1=rd | RAS 动作 |
|----|-----|--------|----------|
| !link | !link | - | 无操作 |
| !link | link | - | Pop |
| link | !link | - | Push |
| link | link | 0 | Push and Pop |
| link | link | 1 | Push |

**说明：**
- `link`：x1 (ra) 或 x5 (t0)
- `!link`：非链接寄存器
- `rs1=rd`：两者相同且为链接寄存器

### 7.4 影响的指令

**函数调用指令：**
- `JAL` (Jump And Link)
- `JALR` (Jump And Link Register)
- `C.JALR` (Compressed JALR)

**函数返回指令：**
- `RET` (即 `JALR x0, x1, 0`)
- `C.JR` (Compressed Jump Register)
- `C.JALR` (Compressed JALR)

### 7.5 RAS 测试方法

**核心思想：** 超过 RAS 容量（12层）时，CPU 无法从 RAS 获取返回地址，需要从其他来源（BTB）获取，导致预测失误。

**测试代码思路：**
```c
// 递归调用超过 12 层
void recursive_func(int depth) {
    if (depth == 0) return;
    recursive_func(depth - 1);
}

// 或使用返回链
void test_rsb_overflow() {
    void *addrs[20];
    for (int i = 0; i < 20; i++) {
        addrs[i] = &ret_func;  // 每次调用返回到不同地址
    }
    // 执行链式调用
}
```

---

## 8. 间接分支预测器

### 8.1 概述

间接分支指令从寄存器获取目标地址。一个间接分支指令可能包含多个分支目标地址，传统的分支目标预测器无法预测。

### 8.2 C910 间接分支预测器

**特性：**
- 基于分支历史的间接分支预测器
- 将间接分支指令的历史目标地址与其分支历史信息关联
- 基于不同的分支历史信息将同一间接分支指令的不同目标地址离散化

**支持的指令：**
- `JALR`（源寄存器不是 x1 或 x5 时）
- `C.JALR`（源寄存器不是 x5 时）
- `C.JR`（源寄存器不是 x1 或 x5 时）

---

## 9. 其他优化结构

### 9.1 Branch and Jump Target Predictor

**功能：** 预测分支和跳转指令的目标地址

**特性：**
- 容量：1024 项
- 结构：2 路组相联
- 支持基于 PC 低位的选择和替换
- 维护 I-Cache 路预测信息

**支持的指令：**
- 条件分支：`BEQ`, `BNE`, `BLT`, `BLTU`, `BGE`, `BGEU`, `C.BEQZ`, `C.BNEZ`
- 无条件跳转：`JAL`, `C.J`

### 9.2 Fast Jump Target Predictor

**功能：** 提高连续跳转时 IFU 的效率

**特性：**
- 位于 IFU 第一级
- 记录第二次跳转指令的地址和目标地址
- 命中时从第一级开始跳转，减少至少一个周期的性能损失

**支持的指令：**
- 条件分支：`BEQ`, `BNE`, `BLT`, `BLTU`, `BGE`, `BGEU`, `C.BEQZ`, `C.BNEZ`
- 无条件跳转：`JAL`, `C.J`
- 函数返回指令

---

## 10. 指令速查表

### 10.1 缓存操作指令

| 指令 | 影响的结构 | 功能 |
|------|-----------|------|
| `ICACHE.IALL` | L1 I-Cache | 无效所有指令缓存 |
| `ICACHE.IALLS` | L1 I-Cache | 广播无效所有指令缓存 |
| `ICACHE.IPA` | L1 I-Cache | 无效物理地址指定的缓存行 |
| `ICACHE.IVA` | L1 I-Cache | 无效虚拟地址指定的缓存行 |
| `DCACHE.CALL` | L1 D-Cache | 清除所有脏数据 |
| `DCACHE.CIALL` | L1 D-Cache | 清除并无效所有数据 |
| `DCACHE.CIPA` | L1 D-Cache | 清除物理地址指定的脏数据 |
| `DCACHE.CVA` | L1 D-Cache | 清除虚拟地址指定的脏数据 |
| `DCACHE.IALL` | L1 D-Cache | 无效所有数据缓存 |
| `DCACHE.IVA` | L1 D-Cache | 无效虚拟地址指定的数据 |
| `DCACHE.IPA` | L1 D-Cache | 无效物理地址指定的数据 |
| `L2CACHE.CALL` | L2 Cache | 清除所有脏数据 |
| `L2CACHE.CIALL` | L2 Cache | 清除并无效所有 |
| `L2CACHE.IALL` | L2 Cache | 无效所有 |

### 10.2 TLB 操作指令

| 指令 | 功能 |
|------|------|
| `SFENCE.VMA` | 刷新 TLB |

### 10.3 分支预测相关 CSR 寄存器

| 寄存器 | 功能 | 影响的结构 |
|--------|------|-----------|
| `mhint` | 机器模式硬件提示寄存器 | I-Cache Way 预测、循环加速 |

**mhint 寄存器位定义：**
| 位 | 名称 | 功能 |
|----|------|------|
| 0 | IWPE | I-Cache Way 预测使能 |
| 1 | LPE | 短循环加速使能 |
| 2 | DPLD | 数据预取使能 |
| 3 | IPLD | 指令预取使能 |

### 10.4 影响 RAS 的指令

| 指令类型 | 指令 | RAS 动作 |
|----------|------|----------|
| 调用 | `JAL rd, offset` | Push (rd 是 x1 或 x5) |
| 调用 | `JALR rd, rs1, offset` | Push (rd 是 x1 或 x5 且 rs1≠rd) |
| 调用 | `JALR rd, rd, offset` | Push+Pop (rd 是 x1 或 x5 且 rs1=rd 且 offset≠0) |
| 返回 | `JALR x0, x1, 0` | Pop |
| 返回 | `C.JR x1` | Pop |
| 返回 | `C.JALR x5` | Pop |

---

## 参考资料

- C910 用户手册
- RISC-V 指令集架构规范

---

*文档版本：1.0*  
*创建日期：2026-02-17*
