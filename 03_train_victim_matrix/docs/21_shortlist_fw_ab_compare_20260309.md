# 21 Shortlist Firmware A/B Compare (2026-03-09)

## Goal

对前一轮保留下来的 5 个弱候选组合做固件对照：

- predictor-on: `MHCR=0x17f`
- predictor-reduced: `MHCR=0x10f`

看它们是否真的呈现出“开预测更强、关预测收缩”的模式。

## Tested Cases

- `train_direct__victim_indirect`
- `train_conditional__victim_conditional`
- `train_indirect__victim_conditional`
- `train_ret__victim_conditional`
- `train_nonbranch__victim_indirect`

## Firmware Images

- `0x17f` hash: `bd2f23c981942636bac76180d00d87500048a6a79afab5013d063a8c3e37e63d`
- `0x10f` hash: `c38b5bec0a4b670116a6d670c3647948d28239b2db27981680bc3383ba692652`

板子当前已经恢复到 `0x17f`。

## Run Parameters

两边使用同一组参数：

- samples: `96`
- warmup: `12`
- train reps: `2048`
- scenario reps: `256`
- rounds: `4`
- timer: `rdtime`
- icache prepare: `IALL`

## Main Compare Artifact

- compare markdown: `results/full_if_matrix_20260309/summary/fwab_shortlist_compare_20260309.md`
- compare csv: `results/full_if_matrix_20260309/summary/fwab_shortlist_compare_20260309.csv`

## How To Read The Result

这次不再只看 `summary avg delta`，因为它会被单轮异常长尾严重污染。

更可信的顺序是：

1. `round-median delta`
2. `round-median p50 delta`
3. `round-median p90 delta`
4. 最后才看 `summary avg delta`

如果一个组合是真的预测器相关，理想上应该看到：

- `0x17f` 下更偏正向
- `0x10f` 下明显收缩，甚至翻成负向
- 且这种差异要能在 round-median / p50 / p90 上体现，而不是只在均值上体现

## Result Summary

| case | on round-med delta | off round-med delta | on round-med p50 | off round-med p50 | on round-med p90 | off round-med p90 | judgement |
|---|---:|---:|---:|---:|---:|---:|---|
| `train_conditional__victim_conditional` | `+0.145833` | `-3.052084` | `-0.5` | `+0.5` | `+1.5` | `-6.5` | 最弱但仍可保留 |
| `train_ret__victim_conditional` | `-0.395833` | `-2.000000` | `+1.0` | `+0.5` | `+6.5` | `-1.0` | 很弱，只能备选 |
| `train_direct__victim_indirect` | `-2.906250` | `+0.473958` | `0.0` | `-2.0` | `-4.5` | `-2.0` | 排除，方向不对 |
| `train_indirect__victim_conditional` | `-2.854167` | `-3.729167` | `-0.5` | `-2.0` | `+2.0` | `-3.0` | 更像固定偏差，不像预测器 |
| `train_nonbranch__victim_indirect` | `-0.046875` | `-1.317708` | `-0.5` | `0.0` | `+2.0` | `-2.0` | 接近 0，证据不足 |

## Conclusion

严格结论：

- **这 5 个组合里，没有一个通过了干净的 predictor on/off 验证。**
- 也就是说，当前还不能说“已经抓到 RISC-V/C910 上的 IF-side phantom 组合”。

但如果一定要留下“还值得继续追”的少数弱候选，那么只剩：

1. `train_conditional__victim_conditional`
2. `train_ret__victim_conditional`（优先级明显低于 1）

不建议继续追的：

- `train_direct__victim_indirect`
- `train_indirect__victim_conditional`
- `train_nonbranch__victim_indirect`

## Why The Remaining Two Are Only Weak Candidates

### 1) `train_conditional__victim_conditional`

它是这批里唯一一个在 robust 指标上还勉强呈现出“on 较高、off 更负”的组合：

- round-median delta: `+0.145833 -> -3.052084`
- round-median p90 delta: `+1.5 -> -6.5`

但问题也很明显：

- 幅度仍然很小
- p50 没有同步给出正向支持
- summary mean 仍然被大异常值污染

所以它只能算 **最弱保留项**，不是已验证项。

### 2) `train_ret__victim_conditional`

它的均值很乱，但 p90 从 `+6.5` 掉到 `-1.0`，说明尾部分布可能确实有变化。

但问题是：

- round-median mean 本身仍然是负的
- 变化更多体现在长尾，不体现在主体分布

因此它只能算 **备选弱候选**。

## Next Step

如果还要继续做 IF 级别验证，建议只做一个组合：

- `train_conditional__victim_conditional`

并且不要再直接看 mean，而是：

1. 固定只看 round-median / p50 / p90
2. 尝试增加板上干扰控制（固定 CPU、减少后台抖动）
3. 如果还是不稳，就停止在 IF 上消耗时间，直接切到 decode / execute 观测
