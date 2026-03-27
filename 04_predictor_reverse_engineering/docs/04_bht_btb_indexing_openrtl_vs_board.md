# BHT/BTB 索引：OpenC910 RTL 与板级 C910 的关系

Date: 2026-03-05

## 1) 结论先行

1. 不能直接假设“你看到的文章结论 = 你的板子实现”。
2. 但从 OpenC910 官方 RTL 看，BHT/BTB/IBP 的确是“PC 位 + 历史（GHR/PATH）”混合索引。
3. 你的板子（TH1520 C910）很可能遵循同类设计思想，但具体位段/组相联/替换策略要以上板逆向为准。

---

## 2) OpenC910 RTL 中可直接读出的索引规则（主证据）

### 2.1 BTB

- `pcgen_btb_index[9:0] = pc_bus[12:3]`
- `branch_index[9:0] = ibdp_addrgen_btb_index_pc[12:3]`
- `branch_tag[9:0] = {pc[19:13], pc[2:0]}`

### 2.2 BHT

- `pcgen_bht_pcindex[9:0] = pc_bus[12:3]`
- BHT pred array 读索引使用 GHR 混合（示例）：
  - `{vghr[12:9], (vghr[8:3] ^ vghr[20:15])}`
- BHT sel array 读索引用 PC：
  - `bht_sel_array_index[6:0] = pcgen_bht_pcindex[9:3]`

### 2.3 IBP (ind_btb)

- 读索引：`ind_btb_rd_index[7:0]` 为 PATH 寄存器分段与 `vghr` 分段异或。
- 写索引：`ind_btb_wr_index[7:0]` 为 retire path 与 `rtu_ghr` 分段异或。

---

## 3) 为什么“板子可能不同”

- OpenC910 是开源版本，板级商用核常有参数/实现裁剪。
- 文档口径（例如某些表述中的 entry/way）与开源 RTL 可能出现版本差异。
- 结论：
  - 结构思想可借鉴；
  - 参数和位段必须实测确认。

---

## 4) 如何大致推测你板子的 index 方法（可执行）

1. **固定 victim PC，扫 attacker PC**：得到冲突热图。  
2. **位翻转实验**：每次只翻一位（或一组位），观察冲突是否显著变化。  
3. **周期实验**：统计 `idx_delta mod P` 在不同 P 下的集中度，推测 set bits。  
4. **历史干预**（BHT/IBP）：固定 PC，切换 history 模式（always/alternating/random），看热图是否迁移。  
5. **替换序列**：A/B/C 访问序列判断 LRU/FIFO/PLRU 倾向。

这正是 `04_predictor_reverse_engineering` 目录当前脚手架的目标：
- `src/exp_btb_index_v1.c`
- `src/exp_btb_replacement_v1.c`
- `src/exp_ibp_history_v1.c`

---

## 5) 参考源码位置（官方 OpenC910）

- `ct_ifu_pcgen.v`（BTB/BHT 的 PC 索引输出）
- `ct_ifu_addrgen.v`（BTB index/tag 形成）
- `ct_ifu_bht.v`（BHT 读索引与 GHR 混合）
- `ct_ifu_ind_btb.v`（IBP/path+ghr XOR 索引）
- `ct_ifu_ind_btb_array.v`（IBP 阵列规模）
- `ct_ifu_btb.v` / `ct_ifu_btb_tag_array.v` / `ct_ifu_btb_data_array.v`（BTB 组织与更新路径）

