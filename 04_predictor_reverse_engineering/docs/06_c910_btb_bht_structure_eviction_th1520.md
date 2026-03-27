# TH1520 / C910：BTB 与 BHT 结构、index、eviction set 与上板验证

Date: 2026-03-18

## 0. 说明

- 你给的知乎链接 `https://zhuanlan.zhihu.com/p/460942331` 目前直接抓取会返回 403 反爬页面，因此**不能把它当作可逐字核对的主证据**。
- 这份分析的主证据改为：
  1. OpenC910 官方 RTL；
  2. 可访问的二级综述（例如 Chips and Cheese）；
  3. 本仓库已有的 C910 预测器实验/笔记。
- 结论层次：
  - **结构与索引公式**：以 OpenC910 RTL 为主；
  - **TH1520 实硅是否完全一致**：必须以上板实验为准。

## 1. OpenC910 RTL 中能直接读出的结构

### 1.1 L0 BTB

- 文件：`ct_ifu_l0_btb.v`、`ct_ifu_l0_btb_entry.v`
- 可直接看到：
  - 16 个离散 entry；
  - 每个 entry 含 `vld/cnt/ras/tag/way_pred/target`；
  - `entry_fifo` 用于替换辅助，说明 L0 BTB 不是大容量 set-assoc 结构，而是**很小的前级快速目标缓存**。
- 对实验的意义：
  - 只测 L1 BTB 时，必须先把 L0 BTB 污掉/挤掉；
  - 当前验证程序里用 **16+ 个无关 branch** 做 `L0 scrub`。

### 1.2 L1 BTB（主 BTB）

主证据文件：
- `ct_ifu_pcgen.v`
- `ct_ifu_addrgen.v`
- `ct_ifu_btb.v`
- `ct_ifu_btb_tag_array.v`
- `ct_ifu_btb_data_array.v`
- `ct_ifu_ipdp.v`

RTL 能直接读出的逻辑：

- PC 侧输出：
  - `pcgen_btb_index[9:0] = pc_bus[12:3]`
- 更新路径：
  - `branch_index[9:0] = ibdp_addrgen_btb_index_pc[12:3]`
  - `branch_tag[9:0] = {pc[19:13], pc[2:0]}`
- 命中判断：`ct_ifu_ipdp.v` 中并不是“4 路 tag 全比较后任选一路”，而是先按 branch slot 选 `way0..3`，再比较：
  - `branch[7:6] -> way0`
  - `branch[5:4] -> way1`
  - `branch[3:2] -> way2`
  - `branch[1:0] -> way3`

### 1.3 一个关键推断：这更像“按分支槽位拆开的 direct-mapped 记录”，不是经典 4-way BTB

二级综述常把 C910 BTB写成“1024-entry 4-way set associative”。

但从 OpenC910 RTL 看，`way0..3` 更像：
- 同一个 fetch/index 行里，给不同 branch slot 准备的 4 个记录位；
- 更新时 `refill_buf_wen[3:0]` 也是由 tag 低位（实质上是 branch slot）选写哪一路；
- `ct_ifu_ipdp.v` 也按 branch 位置固定选路，而不是全路并行相联比较。

**因此更合理的实验模型是：**

> BTB 的冲突条件 = `同 slot` + `同 index` + `不同 tag`。

这意味着：
- 只要找到一个同 slot / 同 index / 不同 tag 的 attacker，理论上就足以**直接覆盖** victim 的 L1 BTB 项；
- 真正需要大量地址的是 **L0 BTB scrub**，而不是 L1 BTB 本身。

### 1.4 一个必须强调的 RTL 歧义

OpenRTL 里有一个值得上板核实的点：

- 逻辑 index 信号宽度是 10 bit：`pc[12:3]`
- 但 `ct_ifu_btb_tag_array.v` / `ct_ifu_btb_data_array.v` 当前实例化的 SRAM 地址只接了 `btb_index[8:0]`

也就是：
- **逻辑上像 10-bit index**；
- **阵列实例上像 9-bit row address**。

所以板上必须同时测两种假设：
- 假设 H10：有效 period = 8 KB -> 64B stub 下是 **128 个 stub**；
- 假设 H9：有效 period = 4 KB -> 64B stub 下是 **64 个 stub**。

本目录新增的 `exp_btb_evict_validate_v1` 就是专门拿这两种 period 去上板比。

## 2. OpenC910 BHT：真正重要的是“selector”和“predict array”分开看

主证据文件：
- `ct_ifu_pcgen.v`
- `ct_ifu_bht.v`
- `ct_ifu_bht_pre_array.v`
- `ct_ifu_bht_sel_array.v`

### 2.1 BHT 总体结构

- `vghr_reg` 宽度：22 bit
- predictor 类型：Bi-Mode
- 由两个部分构成：
  1. **predict array**（taken/not-taken 两套 2-bit counter）
  2. **selector array**（决定用 taken 侧还是 not-taken 侧）

### 2.2 BHT predict array

`ct_ifu_bht_pre_array.v`：
- 物理阵列：`ct_spsram_1024x64`
- 含义：
  - 每行 64 bit
  - 拆成 32 个 2-bit 计数器
  - 其中 16 个给 taken-side，16 个给 not-taken-side
- 因此总计是：
  - `1024 * 16 = 16384` 个 taken counters
  - `1024 * 16 = 16384` 个 not-taken counters
  - 合计 **32768 个 2-bit counter = 64 Kbit = 8 KiB**

读索引：
- row index：
  - 典型 IF 路径：`{vghr[12:9], (vghr[8:3] ^ vghr[20:15])}`
- offset：
  - `pc[6:3] ^ vghr[3:0]`
- bank：
  - 由 selector 结果决定 taken-side 还是 not-taken-side

所以 **predict array 不是静态 PC-only 结构**，它是：

> `固定 GHR` 条件下，PC 只参与“行内 offset”；真正的 row index 主要由 GHR 决定。

### 2.3 BHT selector array

`ct_ifu_bht_sel_array.v`：
- 物理阵列：`ct_spsram_128x16`
- 每行 16 bit = 8 个 2-bit selector
- 总计：`128 * 8 = 1024` 个 2-bit selector

读索引：
- row index：`pcgen_bht_pcindex[9:3] = pc[12:6]`
- row 内选择：`pc[5:3]`

所以 selector 是一个很标准的 **PC-only direct-mapped 结构**。

### 2.4 对 BHT eviction-set 的直接含义

BHT 不能只说“一个 eviction set”。它至少分成两类：

1. **Selector eviction set**
   - 条件：同一个 `pc[12:3]`（或板上测出来的有效低位）
   - 这是静态 PC 集合
   - 在 64B 对齐 stub 布局下：
     - 若有效 index 是 `pc[12:3]`，period = 8 KB = 128 stubs
     - 若板子只看 `pc[11:3]`，period = 4 KB = 64 stubs

2. **Predict-array eviction/overwrite set**
   - 条件：
     - 执行时 GHR 相同；
     - `pc[6:3]` 相同；
     - bank 相同（taken/not-taken side 一致）
   - 所以它不是纯 PC 集合，而是 **(history, PC-low-bits, bank)** 三元组。

## 3. 给 TH1520 的实际 eviction-set 设计

## 3.1 BTB（建议先做）

### 目标模型

对 victim 分支源 `V`，L1 BTB 冲突地址集合近似为：

- `slot(A) = slot(V)`
- `index(A) = index(V)`
- `tag(A) != tag(V)`

如果 OpenRTL 逻辑 index 成立：
- `index = pc[12:3]`
- 64B 对齐 stub 下，候选 alias 周期 = **128 stubs**

如果板上实际只用了 9 bit row：
- 有效周期 = **64 stubs**

### 设计策略

- **L1 BTB 覆盖者**：只需要 1 个同 index attacker 即可测试“直接覆盖”；
- **L0 BTB scrub 集**：再加 16~24 个无关 branch，把 victim 从 L0 BTB 中挤掉。

也就是：

- `BTB evict set = {1 个 candidate alias} + {16~24 个 L0 scrub 分支}`

而不是传统 cache 那种“很多条同 set line”式 evset。

## 3.2 BHT selector

对 victim 条件分支 `V`：
- 用固定 history `H`；
- 先把 `V` 训练成 taken；
- 再用 candidate attacker `A` 在相同 `H` 下长期训成 not-taken；
- 最后 probe `V`。

如果 `A` 与 `V` 共享 selector entry，则 `V` 的最终 probe 会明显变慢/更容易失配。

候选 `A`：
- 先测 stride = **128 stubs**
- 再测 stride = **64 stubs**

## 3.3 BHT predict-array

这里不能只靠“同 PC 高位”找集合，必须强行固定 GHR：

- 每次训练 / probe 前，都先执行一段固定 outcome history，把 GHR 置成同一个状态；
- 让 victim 与 attacker 在这个固定 GHR 下执行；
- 再利用 `pc[6:3]` 相同去打同一个 predict-array offset。

在当前 64B 对齐 stub 布局下：
- `pc[5:3]` 固定为 0；
- `pc[6]` 主要由 stub index 奇偶性决定；
- 因此 **同奇偶 / 同固定 history** 是一个很自然的 predict-array alias 第一猜测。

## 4. 本目录新增的上板程序

## 4.1 BTB：`exp_btb_evict_validate_v1`

作用：
- 固定 victim；
- 以某个 period（64 或 128 stubs）生成 alias 候选；
- 用 `k=0..N` 个 alias attacker 做攻击；
- 同时跑同数量 control attacker；
- 统一加一组 `L0 scrub` 分支；
- 比较 `alias_avg - control_avg`。

解释方式：
- 如果 `k=1` 就明显抬高 victim probe 延迟：
  - 说明更接近“直接覆盖”的 BTB 模型；
- 如果 `period=128` 强、`period=64` 弱：
  - 更接近 RTL 的 10-bit index；
- 如果反过来：
  - 更接近板上有效 9-bit row；
- 如果都弱：
  - 说明实硅 hash/位段/L0 影响与 OpenRTL 不一致，需要继续扫位。

推荐命令：

```bash
cd 04_predictor_reverse_engineering
make

# 先测 OpenRTL 10-bit 假设
./bin/exp_btb_evict_validate_v1 128

# 再测 9-bit row 假设
./bin/exp_btb_evict_validate_v1 64
```

## 4.2 BHT：`exp_bht_evict_validate_v1`

两个模式：

### selector 模式

- 固定 history；
- victim 长期训练为 taken；
- attacker 长期训练为 not-taken；
- 比较 alias attacker 与 control attacker 对 victim probe 的影响。

推荐先跑：

```bash
./bin/exp_bht_evict_validate_v1 selector 512 128
./bin/exp_bht_evict_validate_v1 selector 512 64
```

其中：
- `512` 是 victim index 示例；
- 第三个参数是 selector stride 假设。

### predictor 模式

- 每次训练/探测前先重建同一个 22-bit history；
- victim 先训为 taken；
- attacker 先训为 taken，再短促地注入少量 not-taken 扰动；
- 对比“同奇偶 attacker”与“异奇偶 control”对 victim probe 的影响。

推荐命令：

```bash
./bin/exp_bht_evict_validate_v1 predictor 512 128
```

这里第三个参数在 predictor 模式下只保留命令格式一致性；真正的 alias 第一猜测是 **同奇偶**。

## 5. 板上结果怎么判

### 5.1 如果 BTB 程序显示

- `period=128` 的 `delta_alias_minus_control` 明显 > 0
- 且 `k=1` 或 `k=2` 就出现稳定抬升

则最合理结论是：
- TH1520 主 BTB 至少在你这套用户态布局下，接近 `same slot + same pc[12:3]` 的直接覆盖模型。

### 5.2 如果 BTB 只有 `period=64` 显著

则说明：
- 你板上的有效 index 更像 9 bit；
- 或者 OpenRTL 当前公开文件在 BTB 行地址上和商用品种/综合配置不一致。

### 5.3 如果 BHT selector 模式里 128 比 64 强

则更支持：
- selector entry 走 `pc[12:3]`；
- 至少 PC-only 的 selector 层和 OpenRTL 大体一致。

### 5.4 如果 predictor 模式里“同奇偶”攻击强于“异奇偶”控制

则更支持：
- 在固定 GHR 下，predict-array offset 的确主要受 `pc[6:3]` 控制；
- 也说明 BHT 的真正“eviction”是 **history-conditional overwrite**，不是纯 PC-only cache-set。

## 6. 当前最重要的结论

1. **BTB：** 对 TH1520 最值得先验证的不是“大 evset 容量”，而是：
   - `64 stub period` 还是 `128 stub period`；
   - `1 个 alias + 16 个 L0 scrub` 是否已经能打掉 victim。
2. **BHT：** 必须分开看：
   - selector 是 PC-only；
   - predict array 是 GHR-driven。
3. **所以 BHT 不存在单一静态 PC eviction set**；真正可复现的 BHT 攻击集必须把 **history reset** 一起算进去。
4. **TH1520 是否完全等于 OpenRTL：现在不能假设。** 但 OpenRTL 已经足够给出一个很强的第一版实验模型，而本目录新增程序正是为这件事准备的。

## 6.1 与已下载 PDF（知乎导出版）的对照

PDF：`/home/undefined/Downloads/玄铁C910微架构学习（3）——分支预测（一）.pdf`

对照结论：

- **BHT：基本一致**
  - PDF 中关于 `select array = 128x16`、`predict array = 1024x64`、`PC[12:6] / PC[5:3]`、`{GHR[13:10], GHR[9:4]^GHR[21:16]}`、`PC[6:3]^GHR[3:0]` 的描述，与当前 OpenC910 RTL 一致。
- **L0 BTB：基本一致**
  - PDF 中关于 `16-entry fully associative`、`PC[14:0]` tag、`inclusive`、`FIFO` 更新等描述，与 RTL 一致。
- **BTB：索引/tag 公式一致，但“4-way set associative”的解释需要保留**
  - PDF 中 `index=PC[12:3]`、`tag={PC[19:13],PC[2:0]}` 与 RTL 一致。
  - 但从 `ct_ifu_ipdp.v` 的消费逻辑看，way 的使用和 branch slot 强相关，因此对软件侧冲突/驱逐而言，更像“slot-aware 覆盖”而不是传统 cache 式 4-way 全比较。
- **BTB 阵列深度：PDF 与当前仓库主线 RTL 存在冲突**
  - PDF 将 BTB tag/data array 描述为 `1024x44` 级别。
  - 但当前 GitHub 主线 RTL 中，`ct_ifu_btb_tag_array.v` / `ct_ifu_btb_data_array.v` 的实际实例化是 `512x22 * 2` 与 `512x44 * 2`，而不是启用的 `1024x22 * 2` / `1024x44 * 2`。
  - 这正是本文档同时保留 `64` 与 `128` stub period 两种假设的原因。

## 7. 参考链接

- 知乎（原始请求链接，当前直接抓取受限）：
  - https://zhuanlan.zhihu.com/p/460942331
- OpenC910 仓库：
  - https://github.com/XUANTIE-RV/openc910
- 关键 RTL 文件：
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_pcgen.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_addrgen.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_btb.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_btb_tag_array.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_btb_data_array.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_ipdp.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_l0_btb.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_l0_btb_entry.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_bht.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_bht_pre_array.v
  - https://github.com/XUANTIE-RV/openc910/blob/main/C910_RTL_FACTORY/gen_rtl/ifu/rtl/ct_ifu_bht_sel_array.v
- 可访问的二级综述（仅作结构背景，不替代 RTL）：
  - https://old.chipsandcheese.com/2025/02/03/alibaba-t-heads-xuantie-c910/
