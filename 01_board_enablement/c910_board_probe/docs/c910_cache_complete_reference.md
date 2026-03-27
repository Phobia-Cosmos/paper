# C910 缓存系统完整参考文档

> 目标平台：T-Head C910 (RV64GC + T-Head 扩展)
> 文档版本：3.2
> 创建日期：2026-02-20

> 历史说明：
> 本文档包含一部分早期板级验证结论。凡是涉及“用户态 `rdcycle` 不可用/不可用作主计时”的段落，
> 现在都应以“官方固件 + `perf_event_open + mmap(perf user page) + rdcycle`”为准。

---

## 目录

1. [cache_miss_compare.c 代码分析与问题](#1-cache_miss_comparec-代码分析与问题)
2. [C910 Cache 架构与地址映射](#2-c910-cache-架构与地址映射)
3. [虚拟地址与 Cache 的映射关系](#3-虚拟地址与-cache-的映射关系)
4. [如何正确填满 Cache](#4-如何正确填满-cache)
5. [缓存维护指令集完整参考](#5-缓存维护指令集完整参考)
6. [如何运行缓存指令](#6-如何运行缓存指令)

---

## 1. cache_miss_compare.c 代码分析与问题

### 1.1 总体评价

`cache_miss_compare.c` 的代码存在 **多处逻辑错误**，主要集中在对 PIPT 缓存的地址映射理解不正确，以及 `flush_cache` 的实现有误。

### 1.2 问题一：`flush_cache` 函数并非真正刷新缓存

```c
void flush_cache(char *buf, int size) {
    for (volatile int i = 0; i < size; i += 4096) {
        buf[i] = 0;
    }
}
```

**问题**：这个函数名为 `flush_cache`，但实际上它只是以 4KB 步幅向内存写零，目的是触发页面分配（page fault），而非刷新缓存。执行完此函数后，写入的数据反而**进入了缓存**，与 "flush" 的意图完全相反。

**正确做法**：在 C910 上刷新缓存需要使用特权指令 `dcache.ciall`（清除并使无效整个 D-Cache），这需要 S/M 模式权限。在用户态可通过内核模块代理执行：

```c
#include "cache_ops/cache_ops.h"
void flush_l1_dcache(int cache_fd) {
    ioctl(cache_fd, CACHE_OP_DCACHE_CIALL, 0);
}
```

### 1.3 问题二：measure_scenario1 — "Cold Cache" 测试不成立

```c
void measure_scenario1() {
    char *arr = malloc(L1_DCACHE_SIZE);
    flush_cache(arr, L1_DCACHE_SIZE);  // 这里并未刷新缓存！
    // ... 开始测量
    for (int i = 0; i < L1_DCACHE_SETS; i++) {
        sum += arr[i * L1_DCACHE_LINE];
    }
}
```

**问题**：`flush_cache` 调用后，数据已经在缓存中了（因为刚刚写入），所以后续的读取操作大概率会命中缓存，测不到 "cold cache" 的效果。

**修正**：应在读取前真正刷新缓存：

```c
void measure_scenario1(int cache_fd) {
    char *arr = malloc(L1_DCACHE_SIZE);
    memset(arr, 0, L1_DCACHE_SIZE);    // 初始化数据
    ioctl(cache_fd, CACHE_OP_DCACHE_CIALL, 0);  // 真正刷新 D-Cache
    // 现在开始测量才是 cold cache
}
```

### 1.4 问题三：Set Index 位宽计算错误

代码注释和宏定义中反复出现：

```c
#define L1_DCACHE_SETS 512  // 512 sets (64KB / 64B / 2-way) ← 数值正确
// 注释: Index = bits[11:6] (9 bits, 0-511) ← 位宽错误！
```

**问题**：
- bits[11:6] 实际上只有 **6 位**（11, 10, 9, 8, 7, 6），能编码 2^6 = 64 个 set，而非 512 个。
- 512 个 set 需要 9 位索引，正确的 index 应为 **bits[14:6]**。

**正确的地址分解**（以 64KB / 2-way / 64B line 的 PIPT 缓存为例）：

```
物理地址:
┌────────────────────┬───────────┬──────────┐
│     Tag            │  Index    │  Offset  │
│   bits[63:15]      │ bits[14:6]│ bits[5:0]│
│   (49 bits)        │ (9 bits)  │ (6 bits) │
└────────────────────┴───────────┴──────────┘
```

### 1.5 问题四：test_same_set_access — 同一 Set 测试的地址选择错误

```c
void test_same_set_access() {
    arr[0] = 1;
    arr[64] = 2;     // 这是不同 set，不是同一 set！
    arr[128] = 3;    // 也是不同 set
    arr[192] = 4;    // 也是不同 set
    // ...
    printf("If 0 misses: same set, different way (LRU keeps both)\n");
}
```

**问题**：地址偏移 0, 64, 128, 192 对应的 `bits[14:6]` 分别为 0, 1, 2, 3，它们映射到 **4 个不同的 set**，而非"同一 set 不同 way"。

**要测试同一 Set 不同 Way**，需要两个地址满足 `PA[14:6]` 相同但 `PA[63:15]`（Tag）不同。在 PIPT 缓存中，这意味着：

```
stride = 2^15 = 32768 bytes = 32KB
```

所以 `arr[0]` 和 `arr[32768]` 才可能映射到同一 set（前提是物理地址连续）。

### 1.6 问题五：PIPT 缓存下 malloc 地址不保证物理连续

**核心问题**：C910 的 L1 D-Cache 是 **PIPT**（Physically Indexed, Physically Tagged），即用**物理地址**的 bits[14:6] 做 set index。但 `malloc` 返回的是**虚拟地址**，其物理映射取决于内核页表。

```
4KB 页面内: VA[11:0] = PA[11:0]  （页内偏移相同）
4KB 页面间: VA[14:12] ≠ PA[14:12]（物理页帧号不可控）
```

因此，代码中用虚拟地址的 stride=64B 来遍历 "512 个不同 set" 的假设是有缺陷的：
- **页内（bits[11:6]）**：VA 和 PA 相同，stride=64B 可正确遍历 64 个 set（一页内 4096/64=64 行）
- **跨页（bits[14:12]）**：物理页帧号由内核分配，用户态无法控制，所以剩余 3 位 set index 不确定

**结论**：虚拟地址连续的 32KB 数据最多只能保证覆盖 64 个 set（一页内的 set），不能保证覆盖全部 512 个 set。

### 1.7 问题汇总表

| # | 问题 | 严重程度 | 影响 |
|---|------|---------|------|
| 1 | `flush_cache` 不是真正的缓存刷新 | **严重** | 所有依赖 "cold cache" 的测试结果无效 |
| 2 | Set index 位宽注释错误 (bits[11:6] ≠ 9 bits) | **中等** | 误导对缓存结构的理解 |
| 3 | `test_same_set_access` 地址选择错误 | **严重** | 测试结论完全错误 |
| 4 | 未考虑 PIPT 下虚拟地址与物理地址的映射差异 | **严重** | 所有 set 覆盖测试的可靠性存疑 |
| 5 | `perf_event` 的 `read` 返回值未做错误检查 | **轻微** | 可能读到无效数据 |

---

## 2. C910 Cache 架构与地址映射

### 2.1 缓存层级结构

```
┌─────────────────────────────────────────────────────┐
│                   C910 Core                          │
│                                                      │
│  ┌──────────────────┐    ┌──────────────────┐       │
│  │   L1 I-Cache     │    │   L1 D-Cache     │       │
│  │   64KB, 2-way    │    │   64KB, 2-way    │       │
│  │   VIPT           │    │   PIPT           │       │
│  │   FIFO 替换      │    │   FIFO 替换      │       │
│  │   64B/line       │    │   64B/line       │       │
│  └────────┬─────────┘    └────────┬─────────┘       │
│           └──────────┬───────────┘                   │
│                      ▼                               │
│           ┌──────────────────┐                       │
│           │    L2 Cache      │  (双核共享)           │
│           │   1MB, 16-way   │                       │
│           │   PIPT           │                       │
│           │   FIFO 替换      │                       │
│           │   64B/line       │                       │
│           └────────┬─────────┘                       │
└────────────────────┼─────────────────────────────────┘
                     ▼
                DDR Memory
```

### 2.2 各级缓存参数对比

| 参数 | L1 I-Cache | L1 D-Cache | L2 Cache |
|------|-----------|-----------|----------|
| **容量** | 64 KB | 64 KB | 1 MB |
| **相联度 (Ways)** | 2 | 2 | 16 |
| **缓存行大小** | 64 B | 64 B | 64 B |
| **总行数** | 1024 | 1024 | 16384 |
| **Set 数** | 512 | 512 | 1024 |
| **Index 位宽** | 9 bits | 9 bits | 10 bits |
| **索引方式** | VIPT | PIPT | PIPT |
| **写策略** | — | Write-back | Write-back |
| **替换策略** | FIFO | FIFO | FIFO |
| **一致性协议** | — | MESI | MOESI |
| **读宽度** | 128 bit | 128 bit | 64 B |
| **写宽度** | — | 256 bit | 64 B |
| **包含关系** | 非严格包含于L2 | 严格包含于L2 | — |

### 2.3 L1 D-Cache 地址分解（PIPT）

C910 L1 D-Cache 使用物理地址进行索引和标签匹配：

```
64 位物理地址:
┌───────────────────────────────────────────────────────────┐
│ 63                  15 │ 14          6 │ 5           0 │
│        Tag             │    Index      │    Offset     │
│      (49 bits)         │   (9 bits)    │   (6 bits)    │
│                        │  512 sets     │  64 bytes     │
└────────────────────────┴───────────────┴───────────────┘
```

**计算推导**：
- Offset = log₂(64) = 6 bits → bits[5:0]
- Index = log₂(512) = 9 bits → bits[14:6]
- Tag = 64 - 15 = 49 bits → bits[63:15]

### 2.4 L1 I-Cache 地址分解（VIPT）

I-Cache 使用虚拟地址索引、物理地址标签：

```
虚拟地址用于索引:         物理地址用于标签匹配:
┌──────────┬─────────┐    ┌──────────┬─────────┐
│   VPN    │ Offset  │    │   PPN    │ Offset  │
└──────────┴─────────┘    └──────────┴─────────┘
             │                  │
      bits[14:6] ──→ Index    bits[63:15] ──→ Tag
```

VIPT 的优势：可以在 TLB 查询的同时用虚拟地址的低位进行索引查找，节省一个周期。
由于 64KB/2-way 缓存的一个 way 大小 = 32KB > 4KB page，存在 aliasing 问题，但 C910 通过硬件机制处理。

### 2.5 L2 Cache 地址分解（PIPT）

```
64 位物理地址:
┌───────────────────────────────────────────────────────────┐
│ 63                  16 │ 15          6 │ 5           0 │
│        Tag             │    Index      │    Offset     │
│      (48 bits)         │   (10 bits)   │   (6 bits)    │
│                        │  1024 sets    │  64 bytes     │
└────────────────────────┴───────────────┴───────────────┘
```

**计算推导**：
- 1MB / 64B = 16384 lines
- 16384 / 16-way = 1024 sets
- Index = log₂(1024) = 10 bits → bits[15:6]

---

## 3. 虚拟地址与 Cache 的映射关系

### 3.1 SV39 虚拟地址结构

C910 使用 RISC-V SV39 虚拟内存方案：

```
39 位虚拟地址:
┌────────────┬────────────┬────────────┬──────────────┐
│  VPN[2]    │  VPN[1]    │  VPN[0]    │  Page Offset │
│ bits[38:30]│ bits[29:21]│ bits[20:12]│  bits[11:0]  │
│  (9 bits)  │  (9 bits)  │  (9 bits)  │  (12 bits)   │
└────────────┴────────────┴────────────┴──────────────┘
```

### 3.2 VA → PA 转换与 Cache Index 的关系

对于 4KB 页面（标准页）：

```
虚拟地址:  [...VPN...][11  ...  0]
                        └─页内偏移─┘  ← VA 和 PA 相同
物理地址:  [...PPN...][11  ...  0]

Cache Index = PA[14:6]
            = {PA[14:12], PA[11:6]}
              └──PPN部分──┘ └─页偏移─┘
              (不可控)      (与VA相同)
```

**关键结论**：
- `PA[11:6]`（Index 低 6 位）= `VA[11:6]`，用户态可控，编码 64 个 set
- `PA[14:12]`（Index 高 3 位）来自物理页帧号（PPN），用户态**不可控**
- 因此，通过虚拟地址最多只能确定性地控制 64 个 set，剩余 8 组（2^3）取决于物理分配

### 3.3 不同页面大小的影响

| 页面大小 | 页内偏移位数 | Index 中可控位数 | 可确定的 set 数 |
|---------|------------|----------------|----------------|
| 4 KB | 12 bits (bits[11:0]) | 6 bits (bits[11:6]) | 64 |
| 2 MB (大页) | 21 bits (bits[20:0]) | 9 bits (bits[14:6]) | **512（全部）** |
| 1 GB (巨页) | 30 bits (bits[29:0]) | 9 bits (bits[14:6]) | 512（全部） |

**结论**：使用 2MB 大页时，VA[14:6] = PA[14:6]，可以完全控制所有 512 个 set 的映射。

### 3.4 Set / Way / Tag 关系图解

```
           Set 0          Set 1          ...    Set 511
         ┌─────────┐   ┌─────────┐         ┌─────────┐
Way 0 →  │ Tag | D │   │ Tag | D │   ...   │ Tag | D │  ← 64B data
         ├─────────┤   ├─────────┤         ├─────────┤
Way 1 →  │ Tag | D │   │ Tag | D │   ...   │ Tag | D │  ← 64B data
         └─────────┘   └─────────┘         └─────────┘

Index:      0              1                   511
PA[14:6]:  000000000      000000001            111111111

一个地址的缓存定位过程:
  PA = 0x0000_0000_8004_1A80
  Offset = PA[5:0]  = 0x00 = 0   → 行内第 0 字节
  Index  = PA[14:6] = 0x6A = 106 → Set 106
  Tag    = PA[63:15]              → 与 Set 106 中两个 Way 的 Tag 比较
                                     命中 → 返回数据
                                     未命中 → 从下级存储加载
```

### 3.5 替换策略：FIFO

C910 的 L1 D-Cache、L1 I-Cache 和 L2 Cache 都使用 **FIFO（先进先出）** 替换策略，而非 LRU。

**FIFO 工作方式**（2-way 示例）：

```
状态:  Set N 有 Way0 和 Way1，替换指针 → Way0

1. 第一次加载 addr_A → 放入 Way0, 指针 → Way1
   Way0: [Tag_A | data_A]  Way1: [empty]

2. 第二次加载 addr_B (同 set) → 放入 Way1, 指针 → Way0
   Way0: [Tag_A | data_A]  Way1: [Tag_B | data_B]

3. 第三次加载 addr_C (同 set) → 替换 Way0 (FIFO), 指针 → Way1
   Way0: [Tag_C | data_C]  Way1: [Tag_B | data_B]
   注意: addr_A 的数据被驱逐！即使 addr_A 最近被频繁访问也会被替换。
```

**与 LRU 的区别**：
- LRU 替换最近最少使用的行，FIFO 替换最先进入的行
- FIFO 实现更简单（只需一个指针），但对重复访问模式的适应性不如 LRU
- cache_miss_compare.c 中的注释 "LRU keeps both" 是**错误的**，C910 使用的是 FIFO

---

## 4. 如何正确填满 Cache

### 4.1 为什么 malloc + 顺序访问不能保证填满

如第 3 节分析，对于 PIPT 的 L1 D-Cache，虚拟地址的连续性不等于物理地址的连续性。
使用标准 4KB 页面时，连续虚拟地址的 64KB 数据可能只覆盖部分 set。

### 4.2 方法一：使用 2MB 大页（推荐）

使用 2MB 大页时，页内偏移 = 21 bits，完全覆盖 Cache Index 的 9 bits（bits[14:6]）。

```c
#include <sys/mman.h>

#define L1_SIZE      (64 * 1024)
#define CACHE_LINE   64
#define NUM_SETS     512
#define NUM_WAYS     2

void fill_cache_with_hugepage(void) {
    /* 分配 2MB 大页 */
    char *buf = mmap(NULL, 2 * 1024 * 1024,
                     PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB,
                     -1, 0);
    if (buf == MAP_FAILED) {
        perror("mmap hugepage");
        return;
    }

    /*
     * 在 2MB 大页内，VA[20:0] = PA[20:0]
     * 所以 VA[14:6] = PA[14:6] = Cache Index
     *
     * 填满 Way 0: 访问 512 个不同 set (stride = 64B)
     */
    for (int s = 0; s < NUM_SETS; s++) {
        buf[s * CACHE_LINE] = s;
    }

    /*
     * 填满 Way 1: 地址需要相同 Index 但不同 Tag
     * stride = 512 * 64 = 32KB (2^15)，使 PA[14:6] 相同但 PA[63:15] 不同
     */
    for (int s = 0; s < NUM_SETS; s++) {
        buf[NUM_SETS * CACHE_LINE + s * CACHE_LINE] = s;
    }

    /* 此时 L1 D-Cache 的所有 512 set × 2 way 全部填满 */

    munmap(buf, 2 * 1024 * 1024);
}
```

**大页配置**：

```bash
# 查看可用大页
cat /proc/meminfo | grep Huge

# 分配大页（需要 root）
echo 64 > /proc/sys/vm/nr_hugepages

# 验证
cat /proc/sys/vm/nr_hugepages
```

### 4.3 方法二：使用 /proc/self/pagemap 验证物理地址

对于 4KB 页面，可以通过 pagemap 获取物理地址，验证 set 覆盖情况：

```c
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>

uint64_t virt_to_phys(void *vaddr) {
    uint64_t paddr = 0;
    uint64_t page_size = sysconf(_SC_PAGESIZE);
    uint64_t offset = (uint64_t)vaddr / page_size * sizeof(uint64_t);

    int fd = open("/proc/self/pagemap", O_RDONLY);
    if (fd < 0) return 0;

    lseek(fd, offset, SEEK_SET);
    uint64_t entry;
    read(fd, &entry, sizeof(entry));
    close(fd);

    if (entry & (1ULL << 63)) {
        uint64_t pfn = entry & ((1ULL << 55) - 1);
        paddr = pfn * page_size + ((uint64_t)vaddr % page_size);
    }
    return paddr;
}

int get_cache_set(uint64_t phys_addr) {
    return (phys_addr >> 6) & 0x1FF;  /* bits[14:6] */
}
```

注意：读取 `/proc/self/pagemap` 通常需要 root 权限或 `CAP_SYS_ADMIN`。

### 4.4 方法三：使用 DCACHE.ISW/CSW 按 Way/Set 直接操作

通过内核模块使用 `DCACHE.ISW` 和 `DCACHE.CSW` 指令，可以按 Way 和 Set 精确操作缓存：

```c
/*
 * rs1 编码格式 (64KB D-Cache, w=14):
 *
 * ┌──────┬─────────────┬───────────────┬──────────┐
 * │ bit  │    31        │   14 ... 6    │  5 ... 0 │
 * │ 含义 │   Way        │    Set        │  保留     │
 * │      │ (0 or 1)     │  (0~511)      │  (= 0)   │
 * └──────┴─────────────┴───────────────┴──────────┘
 *
 * 例: Way=0, Set=100 → rs1 = (0 << 31) | (100 << 6) = 0x1900
 *     Way=1, Set=100 → rs1 = (1 << 31) | (100 << 6) = 0x80001900
 */

void invalidate_all_by_set_way(int cache_fd) {
    for (int way = 0; way < 2; way++) {
        for (int set = 0; set < 512; set++) {
            unsigned long rs1 = ((unsigned long)way << 31) | (set << 6);
            /* 需要内核模块支持 DCACHE.ISW */
            ioctl(cache_fd, CACHE_OP_DCACHE_ISW, rs1);
        }
    }
}
```

### 4.5 正确的缓存填满验证流程

```
Step 1: 刷新 L1 D-Cache
        ioctl(fd, CACHE_OP_DCACHE_CIALL, 0)

Step 2: 分配 2MB 大页

Step 3: 以 stride=64B 写入 Way 0
        for (s=0; s<512; s++) buf[s*64] = s;

Step 4: 以 stride=64B 写入 Way 1 (偏移 32KB)
        for (s=0; s<512; s++) buf[32768 + s*64] = s;

Step 5: 验证 — 重新读取上述地址，应全部命中 (0 miss)

Step 6: 访问第 3 个映射到同一 set 的地址 → 触发 FIFO 替换
        buf[65536 + s*64]  (偏移 64KB, 同 Index 不同 Tag)
        → Way 0 的数据被替换 (FIFO)
```

---

## 5. 缓存维护指令集完整参考

### 5.1 指令编码格式

所有 T-Head 缓存维护指令使用 RISC-V custom-0 操作码空间：

```
31       25 24    20 19    15 14  12 11     7 6       0
┌──────────┬────────┬────────┬──────┬────────┬─────────┐
│  funct7  │  rs2   │  rs1   │funct3│   rd   │ opcode  │
│  7 bits  │ 5 bits │ 5 bits │3 bits│ 5 bits │ 7 bits  │
└──────────┴────────┴────────┴──────┴────────┴─────────┘
                                                0001011
                                              (custom-0)
```

对于无操作数指令，`rs1`=`x0`(00000)，`rd`=`x0`(00000)。
对于带地址操作数的指令，地址放在 `rs1` 中，`rd`=`x0`(00000)。

### 5.2 D-Cache 指令详情

#### 5.2.1 全局操作（无操作数）

| 指令 | 语法 | 功能 | 权限 | 机器码 (hex) | 二进制编码 [31:0] |
|------|------|------|------|-------------|------------------|
| **DCACHE.CALL** | `dcache.call` | 将 L1 D-Cache 所有脏行写回下级存储 | M/S | `0x0010000b` | `0000000 00001 00000 000 00000 0001011` |
| **DCACHE.IALL** | `dcache.iall` | 使 L1 D-Cache 所有行无效（不写回） | M/S | `0x0020000b` | `0000000 00010 00000 000 00000 0001011` |
| **DCACHE.CIALL** | `dcache.ciall` | 写回所有脏行，然后使所有行无效 | M/S | `0x0030000b` | `0000000 00011 00000 000 00000 0001011` |

#### 5.2.2 基于虚拟地址的操作（rs1 = 虚拟地址）

| 指令 | 语法 | 功能 | 权限 | 机器码 (hex) | 二进制编码 [31:0] |
|------|------|------|------|-------------|------------------|
| **DCACHE.CVA** | `dcache.cva rs1` | 写回指定 VA 匹配的脏行（当前核心 L1/L2） | M/S | `0x0255000b`* | `0000001 00101 rs1 000 00000 0001011` |
| **DCACHE.CVAL1** | `dcache.cval1 rs1` | 写回指定 VA 匹配的脏行（仅 L1，所有核心） | **M/S/U**† | `0x0245000b`* | `0000001 00100 rs1 000 00000 0001011` |
| **DCACHE.IVA** | `dcache.iva rs1` | 使指定 VA 匹配的行无效（当前核心 L1/L2） | M/S | `0x0265000b`* | `0000001 00110 rs1 000 00000 0001011` |
| **DCACHE.CIVA** | `dcache.civa rs1` | 写回并使指定 VA 匹配的行无效（当前核心 L1/L2） | M/S | `0x0275000b`* | `0000001 00111 rs1 000 00000 0001011` |

> \* 机器码中 rs1 = a0 (x10 = 01010)；实际编码中 rs1 字段随使用的寄存器变化。
> † U 模式需要 `mxstatus.theadisaee=1` 且 `mxstatus.ucme=1`。

#### 5.2.3 基于物理地址的操作（rs1 = 物理地址）

| 指令 | 语法 | 功能 | 权限 | 机器码 (hex) | 二进制编码 [31:0] |
|------|------|------|------|-------------|------------------|
| **DCACHE.CPA** | `dcache.cpa rs1` | 写回指定 PA 匹配的脏行（所有核心 L1/L2） | M/S | `0x0295000b`* | `0000001 01001 rs1 000 00000 0001011` |
| **DCACHE.CPAL1** | `dcache.cpal1 rs1` | 写回指定 PA 匹配的脏行（仅 L1，所有核心） | M/S | `0x0285000b`* | `0000001 01000 rs1 000 00000 0001011` |
| **DCACHE.IPA** | `dcache.ipa rs1` | 使指定 PA 匹配的行无效（所有核心 L1/L2） | M/S | `0x02a5000b`* | `0000001 01010 rs1 000 00000 0001011` |
| **DCACHE.CIPA** | `dcache.cipa rs1` | 写回并使指定 PA 匹配的行无效（所有核心 L1/L2） | M/S | `0x02b5000b`* | `0000001 01011 rs1 000 00000 0001011` |

#### 5.2.4 基于 Way/Set 的操作（rs1 = Way/Set 编码）

| 指令 | 语法 | 功能 | 权限 | 二进制编码 [31:0] |
|------|------|------|------|------------------|
| **DCACHE.CSW** | `dcache.csw rs1` | 按 Way/Set 写回脏行（当前核心 L1） | M/S | `0000001 00001 rs1 000 00000 0001011` |
| **DCACHE.ISW** | `dcache.isw rs1` | 按 Way/Set 使行无效（当前核心 L1） | M/S | `0000001 00010 rs1 000 00000 0001011` |
| **DCACHE.CISW** | `dcache.cisw rs1` | 按 Way/Set 写回并使行无效（当前核心 L1） | M/S | `0000001 00011 rs1 000 00000 0001011` |

**Way/Set 编码格式**（64KB D-Cache, w=14）：

```
rs1:
┌──────┬────────────────┬───────────────┬──────────┐
│ bit  │      31        │  14 ... 6     │ 5 ... 0  │
│ 含义 │     Way        │     Set       │   保留   │
│ 范围 │   0 或 1       │   0 ~ 511     │    0     │
└──────┴────────────────┴───────────────┴──────────┘
```

### 5.3 I-Cache 指令详情

| 指令 | 语法 | 功能 | 权限 | 机器码 (hex) | 二进制编码 [31:0] |
|------|------|------|------|-------------|------------------|
| **ICACHE.IALL** | `icache.iall` | 使当前核心 I-Cache 所有行无效 | M/S | `0x0100000b` | `0000000 10000 00000 000 00000 0001011` |
| **ICACHE.IALLS** | `icache.ialls` | 广播使所有核心 I-Cache 无效 | M/S | `0x0110000b` | `0000000 10001 00000 000 00000 0001011` |
| **ICACHE.IPA** | `icache.ipa rs1` | 使指定 PA 匹配的 I-Cache 行无效（所有核心） | M/S | `0x0385000b`* | `0000001 11000 rs1 000 00000 0001011` |
| **ICACHE.IVA** | `icache.iva rs1` | 使指定 VA 匹配的 I-Cache 行无效（当前核心） | **M/S/U**† | `0x0305000b`* | `0000001 10000 rs1 000 00000 0001011` |

> † U 模式需要 `mxstatus.theadisaee=1` 且 `mxstatus.ucme=1`。

### 5.4 L2 Cache 指令详情

| 指令 | 语法 | 功能 | 权限 | 机器码 (hex) | 二进制编码 [31:0] |
|------|------|------|------|-------------|------------------|
| **L2CACHE.CALL** | `l2cache.call` | 将 L2 Cache 所有脏行写回下级存储 | M/S | `0x0150000b` | `0000000 10101 00000 000 00000 0001011` |
| **L2CACHE.IALL** | `l2cache.iall` | 使 L2 Cache 所有行无效（不写回） | M/S | `0x0160000b` | `0000000 10110 00000 000 00000 0001011` |
| **L2CACHE.CIALL** | `l2cache.ciall` | 写回所有脏行，然后使 L2 Cache 所有行无效 | M/S | `0x0170000b` | `0000000 10111 00000 000 00000 0001011` |

### 5.5 指令编码汇总表（按机器码排序）

| 机器码 (hex) | 指令 | 操作类型 | 操作数 | 目标 |
|-------------|------|---------|--------|------|
| `0x0010000b` | DCACHE.CALL | 清除（写回） | 无 | L1 D-Cache |
| `0x0020000b` | DCACHE.IALL | 使无效 | 无 | L1 D-Cache |
| `0x0030000b` | DCACHE.CIALL | 清除+使无效 | 无 | L1 D-Cache |
| `0x0100000b` | ICACHE.IALL | 使无效 | 无 | L1 I-Cache |
| `0x0110000b` | ICACHE.IALLS | 使无效（广播） | 无 | L1 I-Cache |
| `0x0150000b` | L2CACHE.CALL | 清除（写回） | 无 | L2 Cache |
| `0x0160000b` | L2CACHE.IALL | 使无效 | 无 | L2 Cache |
| `0x0170000b` | L2CACHE.CIALL | 清除+使无效 | 无 | L2 Cache |
| `0x0245000b`* | DCACHE.CVAL1 | 清除（写回） | VA | L1 D-Cache |
| `0x0255000b`* | DCACHE.CVA | 清除（写回） | VA | L1/L2 |
| `0x0265000b`* | DCACHE.IVA | 使无效 | VA | L1/L2 |
| `0x0275000b`* | DCACHE.CIVA | 清除+使无效 | VA | L1/L2 |
| `0x0285000b`* | DCACHE.CPAL1 | 清除（写回） | PA | L1 D-Cache |
| `0x0295000b`* | DCACHE.CPA | 清除（写回） | PA | L1/L2 |
| `0x02a5000b`* | DCACHE.IPA | 使无效 | PA | L1/L2 |
| `0x02b5000b`* | DCACHE.CIPA | 清除+使无效 | PA | L1/L2 |
| `0x0305000b`* | ICACHE.IVA | 使无效 | VA | L1 I-Cache |
| `0x0385000b`* | ICACHE.IPA | 使无效 | PA | L1 I-Cache |

> \* 机器码以 rs1=a0(x10) 编码为例。

### 5.6 权限控制详解

#### mxstatus 寄存器相关控制位

| 控制位 | 功能 |
|--------|------|
| `mxstatus.theadisaee` | T-Head 扩展指令使能主开关。为 0 时所有缓存维护指令均触发非法指令异常。 |
| `mxstatus.ucme` | 用户模式缓存维护使能。控制 U 模式下是否允许执行特定缓存指令。 |

#### U 模式可用指令

仅以下 2 条指令可在 U 模式执行（需同时满足两个条件）：

| 指令 | 条件 1 | 条件 2 |
|------|--------|--------|
| DCACHE.CVAL1 | `mxstatus.theadisaee = 1` | `mxstatus.ucme = 1` |
| ICACHE.IVA | `mxstatus.theadisaee = 1` | `mxstatus.ucme = 1` |

所有其他指令在 U 模式下均触发非法指令异常。

#### 异常类型

| 异常 | 触发条件 |
|------|---------|
| 非法指令 (Illegal Instruction) | 权限不足、控制位未使能、编码无效 |
| 指令页错误 (Instruction Page Fault) | VA 类指令取指时发生页错误 |

---

## 6. 如何运行缓存指令

### 6.1 方法概述

| 方法 | 适用场景 | 权限要求 | 支持的指令 |
|------|---------|---------|-----------|
| 内联汇编（S/M 模式） | 内核模块、裸机 | S 或 M 模式 | 全部 |
| cache_ops 内核模块 | 用户态程序 | root (加载模块) | 全局指令 (CALL/IALL/CIALL) |
| .word 编码 | 编译器不支持助记符时 | 取决于指令 | 全部 |
| U 模式直接执行 | 用户态程序 | ucme 使能 | DCACHE.CVAL1, ICACHE.IVA |

### 6.2 方法一：内核模块代理（cache_ops）

这是当前项目已实现的方法。通过内核模块在 S 模式下执行特权缓存指令，并通过 `/dev/cache_ops` 设备的 ioctl 接口暴露给用户态。

#### 编译和加载

```bash
# 编译内核模块
cd cache_ops/
make KDIR=/usr/src/linux-headers-$(uname -r)

# 加载模块
sudo insmod cache_ops.ko

# 验证
ls -la /dev/cache_ops
dmesg | tail -1
# 应显示: cache_ops: /dev/cache_ops ready (T-Head C910)
```

#### 用户态调用

```c
#include <fcntl.h>
#include <sys/ioctl.h>
#include "cache_ops/cache_ops.h"

int main(void) {
    int fd = open("/dev/cache_ops", O_RDWR);
    if (fd < 0) { perror("open"); return 1; }

    /* 清除并使无效整个 L1 D-Cache */
    ioctl(fd, CACHE_OP_DCACHE_CIALL, 0);

    /* 清除（写回）整个 L1 D-Cache */
    ioctl(fd, CACHE_OP_DCACHE_CALL, 0);

    /* 使无效所有核心的 I-Cache */
    ioctl(fd, CACHE_OP_ICACHE_IALLS, 0);

    /* L2 Cache 清除并使无效 */
    ioctl(fd, CACHE_OP_L2CACHE_CIALL, 0);

    close(fd);
    return 0;
}
```

#### ioctl 命令定义

| ioctl 命令 | 编号 | 对应指令 | 参数 |
|-----------|------|---------|------|
| `CACHE_OP_DCACHE_CALL` | 1 | dcache.call | 无 |
| `CACHE_OP_DCACHE_IALL` | 2 | dcache.iall | 无 |
| `CACHE_OP_DCACHE_CIALL` | 3 | dcache.ciall | 无 |
| `CACHE_OP_DCACHE_CVA` | 10 | dcache.cva | VA (unsigned long) |
| `CACHE_OP_DCACHE_IVA` | 11 | dcache.iva | VA (unsigned long) |
| `CACHE_OP_DCACHE_CIVA` | 12 | dcache.civa | VA (unsigned long) |
| `CACHE_OP_DCACHE_CVAL1` | 13 | dcache.cval1 | VA (unsigned long) |
| `CACHE_OP_DCACHE_CPA` | 20 | dcache.cpa | PA (unsigned long) |
| `CACHE_OP_DCACHE_IPA` | 21 | dcache.ipa | PA (unsigned long) |
| `CACHE_OP_DCACHE_CIPA` | 22 | dcache.cipa | PA (unsigned long) |
| `CACHE_OP_ICACHE_IALL` | 30 | icache.iall | 无 |
| `CACHE_OP_ICACHE_IALLS` | 31 | icache.ialls | 无 |
| `CACHE_OP_ICACHE_IVA` | 32 | icache.iva | VA (unsigned long) |
| `CACHE_OP_ICACHE_IPA` | 33 | icache.ipa | PA (unsigned long) |
| `CACHE_OP_L2CACHE_CALL` | 40 | l2cache.call | 无 |
| `CACHE_OP_L2CACHE_IALL` | 41 | l2cache.iall | 无 |
| `CACHE_OP_L2CACHE_CIALL` | 42 | l2cache.ciall | 无 |

**注意**：当前内核模块中，VA/PA 类指令（编号 10-22, 32-33）已被禁用（返回 `-ENOSYS`），因为直接将用户态地址传给内核态执行可能导致 kernel panic。如需使用，需修改内核模块增加地址验证。

### 6.3 方法二：内核模块中内联汇编

在内核模块中，可以直接使用 T-Head 汇编指令（若编译器支持）或 `.word` 编码：

```c
/* 方式 A: 使用汇编助记符（需要编译器支持 T-Head 扩展） */
asm volatile("dcache.ciall" ::: "memory");
asm volatile("dcache.cva %0" :: "r"(virt_addr) : "memory");
asm volatile("icache.iall" ::: "memory");

/* 方式 B: 使用 .word 机器码（通用，不依赖编译器支持） */
asm volatile(".word 0x0030000b" ::: "memory");  /* dcache.ciall */

/* 带寄存器参数时，需要将地址绑定到 a0 (x10) */
register unsigned long a0 asm("a0") = virt_addr;
asm volatile(".word 0x0255000b" : : "r"(a0) : "memory");  /* dcache.cva a0 */
```

**为何使用 .word**：标准 RISC-V GCC 交叉编译器默认不识别 T-Head 扩展助记符。使用 `.word` 直接嵌入机器码可绕过这一限制。

### 6.4 方法三：用户态直接执行（需 ucme 使能）

如果固件/OpenSBI 已设置 `mxstatus.ucme=1`，以下两条指令可在用户态直接执行：

```c
/* DCACHE.CVAL1: 写回 L1 D-Cache 中指定虚拟地址的脏行 */
void dcache_cval1(void *addr) {
    register unsigned long a0 asm("a0") = (unsigned long)addr;
    asm volatile(".word 0x0245000b" : : "r"(a0) : "memory");
}

/* ICACHE.IVA: 使 I-Cache 中指定虚拟地址的行无效 */
void icache_iva(void *addr) {
    register unsigned long a0 asm("a0") = (unsigned long)addr;
    asm volatile(".word 0x0305000b" : : "r"(a0) : "memory");
}

/* 刷新一段内存范围的 D-Cache（逐行） */
void flush_dcache_range(void *start, size_t size) {
    unsigned long addr = (unsigned long)start & ~63UL;
    unsigned long end = (unsigned long)start + size;
    for (; addr < end; addr += 64) {
        dcache_cval1((void *)addr);
    }
}
```

**检测 ucme 是否使能**：

```c
/* 尝试执行 dcache.cval1，如果触发 SIGILL 则说明 ucme 未使能 */
#include <signal.h>
#include <setjmp.h>

static jmp_buf jmp_env;
static void sigill_handler(int sig) { longjmp(jmp_env, 1); }

int test_ucme_enabled(void) {
    struct sigaction sa = { .sa_handler = sigill_handler };
    sigaction(SIGILL, &sa, NULL);

    if (setjmp(jmp_env) == 0) {
        char dummy = 0;
        register unsigned long a0 asm("a0") = (unsigned long)&dummy;
        asm volatile(".word 0x0245000b" : : "r"(a0) : "memory");
        return 1;  /* 成功执行，ucme 已使能 */
    }
    return 0;  /* 捕获 SIGILL，ucme 未使能 */
}
```

### 6.5 编译注意事项

```bash
# 用户态程序编译（RISC-V 交叉编译）
riscv64-linux-gnu-gcc -O2 -Wall -march=rv64gc -o cache_test cache_test.c

# 内核模块编译
cd cache_ops/
make KDIR=/usr/src/linux-headers-6.6-th1520

# 使用 perf 测量缓存命中率
perf stat -e L1-dcache-loads,L1-dcache-load-misses,cache-misses ./cache_test
```

### 6.6 完整测试示例

```c
/* cache_fill_test.c - 正确的缓存填满与测量示例 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/perf_event.h>
#include <asm/unistd.h>
#include "cache_ops/cache_ops.h"

#define CACHE_LINE   64
#define NUM_SETS     512
#define NUM_WAYS     2
#define L1_SIZE      (NUM_SETS * NUM_WAYS * CACHE_LINE)  /* 64KB */

static long perf_event_open(struct perf_event_attr *attr, pid_t pid,
                            int cpu, int group, unsigned long flags) {
    return syscall(__NR_perf_event_open, attr, pid, cpu, group, flags);
}

int main(void) {
    int cache_fd = open("/dev/cache_ops", O_RDWR);
    if (cache_fd < 0) {
        perror("open /dev/cache_ops (load module first: sudo insmod cache_ops.ko)");
        return 1;
    }

    /* 分配 2MB 大页以保证 VA[14:6] = PA[14:6] */
    char *buf = mmap(NULL, 2 * 1024 * 1024,
                     PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB,
                     -1, 0);
    if (buf == MAP_FAILED) {
        printf("大页分配失败, 回退到普通页（结果可能不精确）\n");
        buf = mmap(NULL, 2 * 1024 * 1024,
                   PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    }

    /* Step 1: 完全刷新 L1 D-Cache */
    ioctl(cache_fd, CACHE_OP_DCACHE_CIALL, 0);

    /* Step 2: 填满 Way 0 (512 行) */
    for (int s = 0; s < NUM_SETS; s++)
        buf[s * CACHE_LINE] = (char)s;

    /* Step 3: 填满 Way 1 (512 行, 偏移 32KB) */
    for (int s = 0; s < NUM_SETS; s++)
        buf[NUM_SETS * CACHE_LINE + s * CACHE_LINE] = (char)s;

    /* Step 4: 测量 — 重新读取应全部命中 */
    struct perf_event_attr pe = {
        .type = PERF_TYPE_HARDWARE,
        .size = sizeof(pe),
        .config = PERF_COUNT_HW_CACHE_MISSES,
        .disabled = 1,
        .exclude_kernel = 1,
        .exclude_hv = 1,
    };
    int perf_fd = perf_event_open(&pe, 0, -1, -1, 0);
    ioctl(perf_fd, PERF_EVENT_IOC_RESET, 0);
    ioctl(perf_fd, PERF_EVENT_IOC_ENABLE, 0);

    volatile int sum = 0;
    for (int s = 0; s < NUM_SETS; s++)
        sum += buf[s * CACHE_LINE];
    for (int s = 0; s < NUM_SETS; s++)
        sum += buf[NUM_SETS * CACHE_LINE + s * CACHE_LINE];

    ioctl(perf_fd, PERF_EVENT_IOC_DISABLE, 0);
    long long misses;
    read(perf_fd, &misses, sizeof(misses));
    printf("重新读取 64KB (应全部命中): misses = %lld\n", misses);
    close(perf_fd);

    /* Step 5: 访问第 3 组地址，触发 FIFO 替换 */
    ioctl(perf_fd, PERF_EVENT_IOC_RESET, 0);
    perf_fd = perf_event_open(&pe, 0, -1, -1, 0);
    ioctl(perf_fd, PERF_EVENT_IOC_RESET, 0);
    ioctl(perf_fd, PERF_EVENT_IOC_ENABLE, 0);

    for (int s = 0; s < NUM_SETS; s++)
        buf[2 * NUM_SETS * CACHE_LINE + s * CACHE_LINE] = (char)s;

    ioctl(perf_fd, PERF_EVENT_IOC_DISABLE, 0);
    read(perf_fd, &misses, sizeof(misses));
    printf("第 3 组 512 行 (触发替换): misses = %lld\n", misses);
    close(perf_fd);

    munmap(buf, 2 * 1024 * 1024);
    close(cache_fd);
    return 0;
}
```

---

## 附录 A: 指令操作范围快速参考

| 操作范围 | D-Cache 指令 | I-Cache 指令 | L2 Cache 指令 |
|---------|-------------|-------------|--------------|
| **当前核心 L1** | CALL, IALL, CIALL, CVA, IVA, CIVA, CSW, ISW, CISW | IALL, IVA | — |
| **所有核心 L1** | CVAL1, CPAL1 | IALLS, IPA | — |
| **当前核心 L1 + L2** | CVA, IVA, CIVA | — | — |
| **所有核心 L1 + L2** | CPA, IPA, CIPA | — | — |
| **仅 L2** | — | — | CALL, IALL, CIALL |

## 附录 B: 机器码快速查找

```
D-Cache 全局:
  dcache.call     = 0x0010000b
  dcache.iall     = 0x0020000b
  dcache.ciall    = 0x0030000b

D-Cache VA (rs1=a0):
  dcache.cval1 a0 = 0x0245000b
  dcache.cva   a0 = 0x0255000b
  dcache.iva   a0 = 0x0265000b
  dcache.civa  a0 = 0x0275000b

D-Cache PA (rs1=a0):
  dcache.cpal1 a0 = 0x0285000b
  dcache.cpa   a0 = 0x0295000b
  dcache.ipa   a0 = 0x02a5000b
  dcache.cipa  a0 = 0x02b5000b

I-Cache:
  icache.iall     = 0x0100000b
  icache.ialls    = 0x0110000b
  icache.iva  a0  = 0x0305000b
  icache.ipa  a0  = 0x0385000b

L2 Cache:
  l2cache.call    = 0x0150000b
  l2cache.iall    = 0x0160000b
  l2cache.ciall   = 0x0170000b
```

---

## 附录 C: Meles 开发板 (C910) 实测结果

> 测试环境：Meles 开发板, T-Head C910 × 4 核, Linux 6.6.119-th1520
> 编译器：gcc 14.2.0 -O2, 2MB 大页, cache_ops 模块已加载

### C.1 时间测量 (clock_gettime)

#### 冷/热缓存对比

| 测试 | 时间 (ns) | 每行 (ns/line) | 说明 |
|------|----------|----------------|------|
| Cold 512 lines | 8,334 | 16.3 | 刷新 D-Cache 后首次读取 |
| Warm 512 lines | 2,334 | 4.6 | 数据已在 L1 中 |

**Cold/Warm 比**: 3.6x → 冷缓存访问明显慢于热缓存，确认 `dcache.ciall` 刷新有效。

#### FIFO 驱逐验证

| 步骤 | 时间 (ns) | 每行 (ns/line) | 说明 |
|------|----------|----------------|------|
| Re-read way0 (warm) | 5,334 | 10.4 | 两路均填满后读 way0 |
| Re-read way0 (evicted) | 4,667 | 9.1 | 第 3 组地址加载后读 way0 |
| Re-read way1 (kept) | 4,000 | 7.8 | way1 未被驱逐 |

**分析**：evicted (9.1) vs kept (7.8) 差距不大，说明被驱逐的 way0 数据仍在 L2 Cache 中 (L2 命中 ~9ns vs L1 命中 ~7.8ns)。

#### 缓存层级延迟

| 数据大小 | Cold (ns/line) | Warm (ns/line) | Warm 行为 |
|---------|---------------|----------------|----------|
| 16 KB | 20.8 | **7.8** | L1 命中 |
| 32 KB | 16.9 | **8.5** | L1 命中 |
| 64 KB | 16.6 | **8.5** | L1 命中（= L1 容量） |
| 128 KB | 15.6 | **7.3** | L2 命中 |
| 256 KB | 15.5 | **7.2** | L2 命中 |
| 512 KB | 15.3 | **7.4** | L2 命中 |
| **1024 KB** | 15.3 | **14.7** | **L2 容量边界 → 延迟翻倍** |
| **2048 KB** | 15.6 | **16.4** | **超出 L2 → DRAM** |

**关键发现**：
- **L1 命中延迟**: ~7-8.5 ns/line（约 13-16 cycles @ 1.85 GHz）
- **L2 命中延迟**: ~7.3 ns/line（由于硬件预取，顺序访问时 L2 延迟与 L1 接近）
- **L2 容量拐点**: 在 512KB → 1024KB 之间，warm 延迟从 7.4 翻倍到 14.7，**确认 L2 = 1MB**
- **DRAM 延迟**: > 1MB 时 warm ~16 ns/line
- **Cold 延迟平坦** (~15-17 ns)：C910 硬件预取器在顺序访问时极其高效，即使冷数据也能流水线化

### C.2 PMU 计数 (perf stat L1-dcache-load-misses)

| 测试 | L1D loads | L1D miss | Miss % | 说明 |
|------|-----------|----------|--------|------|
| Cold 512 lines | 209,174 | 6,023 | 2.88% | 包含进程启动开销 |
| Warm 512 lines | 206,600 | 5,478 | 2.65% | |
| Eviction (3 步) | 218,847 | 6,805 | 3.11% | |
| 32KB hierarchy | 213,760 | 6,378 | 2.98% | |
| 64KB hierarchy | 218,500 | 7,109 | 3.25% | |
| 128KB hierarchy | 222,323 | 7,101 | 3.19% | |
| 512KB hierarchy | 283,184 | 11,230 | 3.97% | 开始出现更多 miss |
| **1024KB hierarchy** | **377,249** | **23,897** | **6.33%** | **L2 容量拐点** |
| **2048KB hierarchy** | **549,696** | **41,340** | **7.52%** | **超出 L2** |

**注意**：PMU 全进程计数包含 ~200K 的基础设施加载（进程启动、ioctl、mmap 等），导致 miss 率被稀释。
但趋势清晰：**1MB 和 2MB 处 miss 数和 miss 率明显上升**，确认 L1=64KB、L2=1MB。

### C.3 测量方法说明

1. **`PERF_COUNT_HW_CACHE_MISSES`（cache-misses）在 C910 上映射的是 LLC (L2) miss，不是 L1 miss**。
   要测量 L1 D-Cache miss，应使用 `PERF_TYPE_HW_CACHE` + `L1D | READ | MISS`，
   或 `perf stat -e L1-dcache-load-misses`。

2. **这是一条历史性结论**：早期固件/配置下，`rdcycle` 在用户态不可直接作为稳定计时来源。  
   **当前主线不再采用这里的替代方案**，而统一使用：
   `perf_event_open + mmap(perf user page) + rdcycle`。

3. **C910 硬件预取**极其激进，顺序读取时几乎完全掩盖了 L1 miss 延迟。
   如需观察纯 L1 miss 延迟，应使用**随机访问模式**或**指针追踪 (pointer chasing)**。

---

*文档版本: 3.2*
*创建日期: 2026-02-20*
*更新: 增加历史说明，标注 rdcycle 旧结论已过时*
*基于: T-Head C910 用户手册 Chapter 15, cache_ops 内核模块源码*
