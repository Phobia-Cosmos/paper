# C910 I-Cache 基础补充：VIPT/PIPT、alias 与阵列结构

Date: 2026-03-05

> 目的：回答你提出的 3 个问题，并给出可执行验证实验；同时把 `data_array` / `tag_array` 结构画清楚。

---

## 1. 先把关键参数算清楚

以你给出的 C910 I-Cache 配置为准：

- 容量：64KB
- 组相联：2-way
- Cache line：64B
- Set 数：`64KB / (64B * 2) = 512`
- 行内偏移（line offset）：`log2(64)=6` 位（地址 `[5:0]`）
- Set 索引位：`log2(512)=9` 位（地址 `[14:6]`）

因此，访问某条 I-Cache line 需要的低位范围是：
- `index + line_offset = 9 + 6 = 15` 位，即地址 `[14:0]`

而 4KB 页的页内偏移只有 12 位（地址 `[11:0]`）。

---

## 2. 你问的核心概念

## 2.1 “缓存索引超过页内偏移大小”到底是什么意思？

就是：
- 缓存找 set 需要用到的地址位，超出了页内偏移 `[11:0]`；
- 以这里为例，set index 用 `[14:6]`，其中 `[14:12]` 已经不在页内偏移里了。

换句话说，索引 set 时要用到“页号相关位”（VA 的 VPN 部分 / PA 的 PPN 部分），不再是纯页内偏移位。

## 2.2 为什么这时 PIPT 要先过 TLB/MMU 才能索引？

PIPT = **Physically Indexed, Physically Tagged**，set index 用的是 PA 位。

- 需要的 set bits 是 `PA[14:6]`；
- 但在地址翻译前，CPU 只有 VA，没有 PA；
- 尤其 `PA[14:12]` 不是 VA 页内偏移可直接等同的位，必须等 TLB 给出映射后才知道。

所以当索引位超过页内偏移时，PIPT 不能“先索引后翻译”，只能先翻译或至少等待翻译关键位。

## 2.3 VIPT 的 alias（synonym）问题是什么？

VIPT = **Virtually Indexed, Physically Tagged**。

- 用 VA 选 set（快，可和 TLB 并行）；
- 用 PA tag 做命中比较（保证最终正确性）。

alias/synonym 问题：
- 两个不同 VA 映射到同一 PA；
- 若它们的 VA set index 不同，就可能把“同一物理行”放进两个不同 set（副本）。

对 D-Cache（可写）这会引出一致性风险（一个副本被改，另一个副本陈旧）。
对 I-Cache（只读）风险小很多，但仍可能出现“重复占用容量/冲突行为异常”的现象。

---

## 3. 为什么会有 “4KB × 组相联数” 这个上限

若希望“索引只用页内偏移位”（避免 synonym 风险、也便于并行），则：

- `set_bits + line_offset_bits <= page_offset_bits`
- `set_bits + 6 <= 12`（4KB 页）
- `set_bits <= 6`，即 `sets <= 64`

缓存容量上限：
- `capacity = sets * line_size * ways`
- `<= 64 * 64B * ways = 4KB * ways`

所以容量做大后，常见做法是：
- I$ 用 VIPT（并行翻译 + 访问）；
- D$ 用 PIPT（避免 VIPT 数据别名一致性问题）。

---

## 4. data_array 结构图（bank / set）

你给出的信息：
- 8 个 SRAM 宏，每个 `2048 x 32bit`
- 2-way，每 way 4 bank
- 访问索引用 `PC[14:4]`（11 位）

11 位索引可分解为：
- `set_idx = PC[14:6]`（9 位，0..511）
- `pkt_idx = PC[5:4]`（2 位，0..3）

因此每个 bank 有 `512 * 4 = 2048` 行，正好对应 `2048 x 32`。

### 4.1 逻辑组织

```text
Way0:
  Bank0 (2048x32)  \
  Bank1 (2048x32)   >  同一行并读 -> 128b instruction packet
  Bank2 (2048x32)  /
  Bank3 (2048x32)

Way1:
  Bank4 (2048x32)  \
  Bank5 (2048x32)   >  同一行并读 -> 128b instruction packet
  Bank6 (2048x32)  /
  Bank7 (2048x32)
```

### 4.2 行映射关系（关键）

```text
row_idx = PC[14:4] = { set_idx[14:6], pkt_idx[5:4] }

每个 set 有 4 个 packet（每个 128b = 16B）：
  pkt_idx=0 -> line bytes [15:0]
  pkt_idx=1 -> line bytes [31:16]
  pkt_idx=2 -> line bytes [47:32]
  pkt_idx=3 -> line bytes [63:48]
```

> 也就是：一条 64B cache line 被切成 4 份 16B；每次 data_array 带宽是 128b，所以 refill 一条 line 需 4 次写入。

---

## 5. tag_array 结构图

你给出的信息：
- `512 x 59bit` SRAM
- 每 set 含：两路 tag+valid + 1 个 FIFO 位
- 每路 tag 宽度：`valid(1) + ptag(28) = 29bit`

### 5.1 每个 set 的 59bit 组成

```text
bit[58]    : fifo_bit (下次替换路选择)
bit[57:29] : wayA {valid, ptag[27:0]}  (29bit)
bit[28:0]  : wayB {valid, ptag[27:0]}  (29bit)
```

> 你贴的拼接式是 `{fifo, valid+ptag, valid+ptag}`，本质就是 `1 + 29 + 29 = 59`。  
> wayA/wayB 对应 way0/way1 的精确方向，最终以 RTL 写使能掩码定义为准。

### 5.2 替换策略（按你提供内容）

- 策略：FIFO
- 每次 refill 完成后翻转 `fifo_bit`
- 下一次替换走另一 way

---

## 6. 实验验证设计（先做基础，不做深逆向）

## E1：验证 I$ 的 VIPT-synonym 现象（同 PA、不同 VA）

**目标**：观察“同一物理页的两虚拟别名”在 I$ 上的 set 行为差异。  

**方法**：
1. 用 `memfd_create` + `mmap(MAP_SHARED)` 把同一物理页映射成 `va1` 和 `va2`。  
2. 让 `va1[14:6] != va2[14:6]`（确保 set index 不同）。  
3. 在页里放同样的可执行 stub（`mprotect + fence.i`）。  
4. Prime：反复执行 `va1`。  
5. Probe：测第一次执行 `va2` 的延迟，再测第二次。  

**预期**：
- 若出现 synonym 副本行为，`va2` 首次访问更像 miss，之后转 hit；
- 然后再回探 `va1/va2`，可看到二者各自热态行为。

---

## E2：验证 D$ 用 PIPT 时“同 PA 双映射无数据 alias 异常”

**目标**：验证 D$ 不会因 VA 不同产生“陈旧副本”。

**方法**：
1. 同样构造同 PA 的 `va1/va2` 双映射。  
2. `*va1 = x` 后立即读 `*va2`，循环多次并计时。  
3. 再做反向 `*va2 -> read va1`。  

**预期**：
- 数值始终一致；
- 不需要专门“按 VA 逐份失效”来保持一致性（与 VIPT D$ 风险形成对照）。

---

## E3：验证“索引超过页偏移时，PIPT 对 TLB 更敏感”

**目标**：观察 DTLB miss 对 L1D 访问路径的影响。

**方法**：
1. 设计两组访问：
   - TLB-hot：小页数循环访问（TLB 可驻留）；
   - TLB-cold：大页数跨页跳访（冲掉 DTLB）。
2. 尽量让数据本身保持 L1/L2 热，减少内存带宽干扰。  
3. 比较两组单次访问延迟分布（p50/p90/p99）。

**预期**：
- TLB-cold 组延迟显著抬升；
- 支持“PIPT 索引关键位依赖翻译结果”的工程直觉。

---

## E4：验证 data_array 的 “4x16B 组成 64B line” 现象

**目标**：从时序上观察 line 内 16B packet 粒度。

**方法**：
1. 构造跨 64B line 边界的指令流。  
2. 对比 16B 对齐跳转点与跨 packet 跳转点的首次访问代价。  
3. 结合 `fence.i` 与冲刷手段（若有 `cache_ops` 可辅助）重复采样。

**预期**：
- 首次访问模式体现 refill 的分段特征（统计上可见）。

---

## 7. 你这轮最该先做的两件事

1. **先跑 E1 + E2**：最快把 VIPT synonym 与 PIPT 数据一致性差异“实验化”。  
2. **再跑 E3**：把你问的“为什么先 TLB 再索引”转成可测现象。

---

## 8. 已提供的可运行示例代码（本仓库）

### 8.1 两个不同 VA 映射同一 PA 的示例

文件：`04_predictor_reverse_engineering/src/demo_va_same_pa.c`

作用：
- 用 `memfd_create + mmap(MAP_SHARED)` 建立两个不同 VA 映射；
- 先做“写 va1 读 va2 / 写 va2 读 va1”一致性验证；
- 再尝试用 `/proc/self/pagemap` 输出 PFN（root 下可直接看到同一 PFN）。

运行：

```bash
cd <repo_root>/04_predictor_reverse_engineering
make
./bin/demo_va_same_pa
sudo ./bin/demo_va_same_pa
```

### 8.2 data_array 的 pkt_idx/bank 地址分解示例

文件：`04_predictor_reverse_engineering/src/demo_data_array_pkt_bank.c`

作用：
- 逐个打印同一 cache line 内偏移 0..63 时的：`set_idx / pkt_idx / row_idx / word_lane(bank)`；
- 直观看到 `PC[5:4]` 每 16B 变化一次（对应 4 个 packet），`PC[3:2]` 选择 packet 内 32b lane。

运行：

```bash
cd <repo_root>/04_predictor_reverse_engineering
make
./bin/demo_data_array_pkt_bank
```
