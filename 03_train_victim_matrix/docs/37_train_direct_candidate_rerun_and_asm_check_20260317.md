# direct-train 候选复测与关键汇编检查（2026-03-17）

## 1. 本次目的

这次只看 `exp_full_train_victim_if_matrix.c` 里 `train_direct__victim_*` 这一行里相对更像候选的组合，并且直接核对最终二进制里的关键汇编，确认源码中的训练/受害指令序列有没有被汇编器改写。

当前板子固件：

- `/boot/fw_dynamic.bin` sha256 = `d08b5731d3704325271664fa6529fe14d5609d6078e401b6d9d7565ae7ae7e9a`
- 为 **official-minpatch** 版本
- 关闭了 `mhint` 中的：
  - `DPLD`
  - `IPLD`
  - `IWPE`

也就是这轮复测是在 **I-side prefetch / I-cache way prediction 关闭** 的环境里做的。

---

## 2. 已修正的源码 TODO

`src/exp_full_train_victim_if_matrix.c` 中原来的 TODO：

> 为什么这样间接分支指令就会落在 60，它比 nop 填充多了哪些东西？

现在已经在源码中直接回答。

结论是：

- 普通 direct / nonbranch 布局：`15 * 4B = 60B`，所以 source 正好落在 line offset `0x3c`
- indirect 布局里，在真正的 `jalr` 前面还要先放两条 4B 指令：
  - `auipc t0, %pcrel_hi(target)`
  - `addi  t0, t0, %pcrel_lo(...)`
- 这两条 setup 一共占了 `8B`
- 所以只需要再放 `52B` padding，也就是 `13` 个 nop

因此：

- `LINE_END_NOP_INSNS = 15`
- `JALR_PREP_NOP_INSNS = 13`

两者最终都把 source 放到 `+0x3c`。

---

## 3. 关键汇编核对

二进制：

- `03_train_victim_matrix/bin/exp_full_train_victim_if_matrix`

### 3.1 train_direct

```asm
000000000001403c <train_direct_source_matrix>:
   1403c: 7c50006f   j 15000 <train_direct_target_matrix>
```

这部分是干净的单条 direct jump。

### 3.2 train_indirect

```asm
0000000000018000 <train_indirect_entry_matrix>:
   18000: 00001297   auipc t0,0x1
   18004: 00028293   mv    t0,t0
   18008: 00000013   nop
   ...
   18038: 00000013   nop

000000000001803c <train_indirect_source_matrix>:
   1803c: 00028067   jr t0 # 19000 <train_indirect_target_matrix>
```

这个和设计一致：

- `0x18000` 到 `0x18038` 是 setup + padding
- 真正的 source `jalr/jr` 在 `0x1803c`

### 3.3 victim_indirect

```asm
000000000001f000 <victim_indirect_entry_matrix>:
   1f000: 00001297   auipc t0,0x1
   1f004: 00028293   mv    t0,t0
   1f008: 00000013   nop
   ...
   1f038: 00000013   nop

000000000001f03c <victim_indirect_source_matrix>:
   1f03c: 00028067   jr t0 # 20000 <victim_indirect_target_matrix>
```

这部分也是干净的单条 indirect source。

### 3.4 victim_ret

```asm
000000000002303c <victim_ret_source_matrix>:
   2303c: 00008067   ret
```

这部分也是干净的单条 `ret`。

### 3.5 victim_conditional —— 发现关键问题

```asm
000000000002103c <victim_conditional_source_matrix>:
   2103c: 00001463   bnez zero,21044 <victim_conditional_fallthrough_matrix>
   21040: 7c10006f   j    22000 <victim_conditional_target_matrix>
```

源码写的是：

```asm
beq zero, zero, victim_conditional_target_matrix
```

但是最终二进制里 **不是单条 BEQ**，而是被 GAS 改写成了：

1. 一条反条件短分支（这里是 `bnez zero, +8`，永远不跳）
2. 后面再接一条 `j target`

原因：

- RISC-V B-type branch 只有 **±4 KiB** 范围
- 当前 `victim_conditional_source_matrix (0x2103c)` 到 `victim_conditional_target_matrix (0x22000)` 的距离是 `4036B`
- 汇编器为处理远目标，使用了 long-branch expansion

这意味着：

- 条件 source 虽然还在 `0x2103c`
- 但架构控制流真正到远目标，已经不是“单条条件分支”完成的
- 而是“条件分支 + 紧跟的一条 direct jump”共同完成的

**这个会污染我们对 `victim_conditional` 的解释。**

同样的问题也出现在 `train_conditional_source_matrix`。

---

## 4. 因此，当前 `train_direct` 行里哪些 case 还算有效

从“汇编序列是干净单源指令”这个角度：

### 仍然可作为当前候选继续看的

- `train_direct__victim_indirect`
- `train_direct__victim_ret`

### 当前不应再高优先级解读的

- `train_direct__victim_conditional`

原因不是它没信号，而是 **victim conditional 的编码已经不是我们以为的单条 conditional branch**。

### 参考控制

- `train_direct__victim_direct`

这个不是 Phantom asymmetric case，但可以拿来做同一行的参考对照。

---

## 5. 本次复测配置

命令参数：

- `samples=64`
- `warmup=12`
- `train_reps=2048`
- `scenario_reps=256`
- `rounds=6`
- `timer=rdcycle`

运行脚本：

- `scripts/run_full_if_matrix_case.sh`

标签：

- `direct_candidates_mhintoff_20260317__train_direct__victim_conditional`
- `direct_candidates_mhintoff_20260317__train_direct__victim_indirect`
- `direct_candidates_mhintoff_20260317__train_direct__victim_ret`
- `direct_candidates_mhintoff_20260317__train_direct__victim_direct_ref`

---

## 6. 结果汇总

### 6.1 跨 6 轮汇总

| case | mean delta(c-a) | median delta | trimmed mean | pos/neg | 备注 |
|---|---:|---:|---:|---:|---|
| `train_direct__victim_indirect` | `+3330.79` | `+4081.60` | `+3961.95` | `5/1` | 当前最像样的 direct-train 候选 |
| `train_direct__victim_ret` | `+3063.51` | `+3614.81` | `+3543.21` | `5/1` | 也偏正，但稳定性稍弱于 indirect |
| `train_direct__victim_conditional` | `+2982.83` | `+1362.68` | `+1640.43` | `5/1` | 数值偏正，但 conditional 编码有污染，不宜直接信 |
| `train_direct__victim_direct` | `+230.10` | `+314.81` | `+316.68` | `3/3` | 接近零，作为当前参考更合理 |

### 6.2 round 级结果

#### `train_direct__victim_indirect`

- `+3286.77`
- `+5992.28`
- `-1930.44`
- `+1692.31`
- `+4876.44`
- `+6067.38`

#### `train_direct__victim_ret`

- `+5771.11`
- `+3287.95`
- `+1172.13`
- `+5852.72`
- `+3941.67`
- `-1644.52`

#### `train_direct__victim_direct` 参考对照

- `-1997.53`
- `+1947.31`
- `+1021.30`
- `-1310.23`
- `-391.67`
- `+2111.42`

可以看到：

- `direct -> direct` 基本围绕 0 摆动
- `direct -> indirect` 和 `direct -> ret` 大多数轮次是正向的
- 所以这两项比 direct->direct 更值得保留

但还不能据此直接下 Phantom 结论，因为这仍然是 **coarse full IF matrix**：

- probe 的还是 training-side target
- 还不是论文 Figure 5A 那种 mirror `C'`
- 也没有更强负对照

---

## 7. 当前判断

### 可以先保留的 direct-train 候选

1. `train_direct__victim_indirect`
2. `train_direct__victim_ret`

### 暂时降级的

1. `train_direct__victim_conditional`
   - 不是因为没有正值
   - 而是因为汇编器把它扩成了 “conditional + j”
   - 这会让 frontend/source 语义解释变脏

---

## 8. 下一步建议

如果继续沿 `train_direct` 方向往下做，顺序应该是：

1. **先修 conditional 编码问题**
   - 把 conditional target 放回 ±4 KiB 内
   - 保证 source 真的是单条 B-type 指令

2. **优先做 `direct -> indirect` case-specific follow-up**
   - 保持 source 低 12 位对齐
   - 加更强 negative control
   - 最好转到 mirrored `C'` 或 decode/EX 通道

3. **其次看 `direct -> ret`**
   - 目前偏正
   - 但需要继续排除 return-site 特有布局效应

