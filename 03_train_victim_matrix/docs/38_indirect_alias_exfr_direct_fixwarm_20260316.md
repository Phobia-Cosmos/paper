# 38 indirect alias EX-FR（direct victim）fix-warm 复测结论（2026-03-16）

## 目的

在 `indirect_alias__victim_direct` 已经表现出 **弱 IF 正向迹象** 的前提下，继续验证：

- `A+`：indirect `jalr` 训练源，与 victim `B` 低 12 位匹配
- `A-`：indirect `jalr` 训练源，与 victim `B` 低 12 位不匹配
- `B`：direct `jal`
- `C`：预测目标，内部只做 **一次对共享 D-cache line `T` 的 load**

如果 `B` 执行后，`A+` 相对 `A-` 更稳定地让 `T` 变快，则说明 `C` 很可能进入了 **EX**。

## 本次修正

首轮 EX-FR 版本中，预热 `C` 代码时直接调用了真实的 `indirect_probe_target_exfr()`，这条路径本身会 **架构性读取 `T`**。  
本次修复改为：

- 新增 `indirect_probe_target_exfr_warm()`
- warm path 只预热 `C` 的代码，不再访问 `T`

因此这次复测更干净，能更直接回答“victim 触发的预测路径是否真的把 `T` 带入 D-cache”。

## 运行命令

```bash
bash 03_train_victim_matrix/scripts/run_indirect_alias_exfr_case.sh \
  lab-riscv \
  indirect_exfr__victim_direct \
  indirect_exfr__victim_direct_rdcycle_r16_fixwarm_20260316 \
  48 8 2048 256 16 rdcycle
```

## 结果文件

- pretty:
  - `results/indirect_alias_exfr_20260316/indirect_exfr__victim_direct_rdcycle_r16_fixwarm_20260316_pretty.txt`
- summary csv:
  - `results/indirect_alias_exfr_20260316/summary/indirect_exfr__victim_direct_rdcycle_r16_fixwarm_20260316_summary.csv`
- summary md:
  - `results/indirect_alias_exfr_20260316/summary/indirect_exfr__victim_direct_rdcycle_r16_fixwarm_20260316_summary.md`
- raw:
  - `results/indirect_alias_exfr_20260316/raw/indirect_exfr__victim_direct_rdcycle_r16_fixwarm_20260316/`

## 关键汇总

16 轮 aggregate：

- `pos_adv_vs_neg_mean_avg = -35.98 cycles`
- `pos_adv_vs_neg_mean_median = -33.26 cycles`
- `pos_adv_vs_neg_pos_rounds = 8`
- `pos_adv_vs_neg_neg_rounds = 8`
- `pos_adv_vs_ctrl_mean_avg = -134.09 cycles`
- `pos_adv_vs_ctrl_mean_median = -53.39 cycles`

解释：

- “advantage”为**正值**时，表示 `positive` 比对照臂更快
- 这里 `positive vs negative` 的平均值和中位数都没有稳定为正
- 16 轮里正负各半，方向不收敛

## 结论

当前这套 **EX-FR** 设计，在 `indirect train -> direct victim` 这个 case 上：

- **不能稳定支持 EX 成立**
- 最多只能说：偶尔能看到局部正向，但没有达到可重复、可归因的程度

因此当前更稳妥的判断是：

1. 这个 case 目前仍只停留在 **IF 弱正向候选**
2. 不能据此声称 `C` 已经稳定进入 EX

## 对方法本身的判断

本次修复后，结果没有变成更强的稳定正向，说明：

- 之前的 warm-path 污染并不是唯一问题
- 当前 EX-FR 仍然受较强噪声影响，或者这个 case 本身确实到不了 EX

也就是说，这次复测的价值在于 **把“假阳性解释”进一步排除了**。

## 下一步

如果要继续推进 EX 阶段，建议按下面顺序做：

1. **先做 D-cache FR 正控**
   - 明确证明：当 `C` 被架构性执行时，当前 `T` 的 FR 通道能稳定拉开 hit/miss 差
2. **固定 `T` 的 VA / set**
   - 尽量减少不同轮次 probe set 漂移带来的噪声
3. **再测第二个 EX 候选 case**
   - 优先 `indirect_exfr__victim_ret`
   - 其次 `indirect_exfr__victim_conditional`
4. 如果 EX 依然不稳定，则把主线切回：
   - IF / 未来 ID 通道
   - 不把 EX 当作当前必须成立的前提
