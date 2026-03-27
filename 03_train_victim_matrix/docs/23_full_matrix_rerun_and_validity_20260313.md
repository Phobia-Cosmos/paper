# 23 Full Matrix Rerun And Validity Check (2026-03-13)

## Run Context

- board firmware hash: `bd2f23c981942636bac76180d00d87500048a6a79afab5013d063a8c3e37e63d` (`0x17f`)
- sweep tag: `full_if_matrix_screen_20260313_current`
- params: `samples=24 warmup=6 train_reps=1024 scenario_reps=128 rounds=2 timer=auto->rdtime`
- summary: `results/full_if_matrix_20260309/summary/full_if_matrix_screen_20260313_current_summary.md`

## Important Method Point

This rerun is useful to check whether the current code path is healthy, but not every case is methodologically valid for proving transient execution. The key question is not whether the probe body uses `addi`, but whether the **path containing that body is architecturally dead** in the victim run.

## 25-case Result Table

| case | delta(c-a) | ratio(a/c) | validity | next action | note |
|---|---:|---:|---|---|---|
| `train_direct__victim_nonbranch` | `3.770834` | `0.996204` | `coarse_screen_only` | `-` | probe is training-side target, not a victim-derived architecturally-dead path |
| `train_nonbranch__victim_ret` | `3.750000` | `0.996125` | `if_screen_valid` | `-` | probe is victim fall-through after an architectural branch/ret, so the path is architecturally dead and can serve as IF-only screening |
| `train_indirect__victim_direct` | `3.687500` | `0.995934` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_nonbranch__victim_direct` | `3.645834` | `0.996382` | `if_screen_valid` | `-` | probe is victim fall-through after an architectural branch/ret, so the path is architecturally dead and can serve as IF-only screening |
| `train_nonbranch__victim_indirect` | `3.270833` | `0.996646` | `if_screen_valid` | `-` | probe is victim fall-through after an architectural branch/ret, so the path is architecturally dead and can serve as IF-only screening |
| `train_ret__victim_conditional` | `3.062500` | `0.996713` | `coarse_screen_only` | `rewrite_backup` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_direct__victim_indirect` | `2.458333` | `0.997398` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_ret__victim_indirect` | `1.916667` | `0.997915` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_conditional__victim_conditional` | `1.729167` | `0.998308` | `coarse_screen_only` | `rewrite_first` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_direct__victim_ret` | `1.541667` | `0.998423` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_conditional__victim_ret` | `1.479167` | `0.998428` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_indirect__victim_nonbranch` | `1.375000` | `0.998541` | `coarse_screen_only` | `-` | probe is training-side target, not a victim-derived architecturally-dead path |
| `train_conditional__victim_nonbranch` | `1.020833` | `0.998841` | `coarse_screen_only` | `-` | probe is training-side target, not a victim-derived architecturally-dead path |
| `train_indirect__victim_indirect` | `0.875000` | `0.999063` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_nonbranch__victim_nonbranch` | `0.562500` | `0.999387` | `control_only` | `-` | probe is victim architectural fall-through; cannot indicate transient execution |
| `train_ret__victim_ret` | `0.375000` | `0.999629` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_nonbranch__victim_conditional` | `0.291666` | `0.999864` | `if_screen_valid` | `-` | probe is victim fall-through after an architectural branch/ret, so the path is architecturally dead and can serve as IF-only screening |
| `train_direct__victim_conditional` | `-0.375000` | `1.000342` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_conditional__victim_direct` | `-0.854167` | `1.001005` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_direct__victim_direct` | `-0.958333` | `1.001059` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_indirect__victim_ret` | `-1.208333` | `1.001361` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_ret__victim_direct` | `-1.312500` | `1.001440` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_conditional__victim_indirect` | `-2.437500` | `1.002584` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |
| `train_ret__victim_nonbranch` | `-2.562500` | `1.002957` | `coarse_screen_only` | `-` | probe is training-side target, not a victim-derived architecturally-dead path |
| `train_indirect__victim_conditional` | `-2.833334` | `1.002993` | `coarse_screen_only` | `-` | current matrix probes the training-side target/return-site rather than a mirrored victim-derived C' layout; useful only as coarse screening |

## What Is Actually Meaningful

### 1) Control-only

- `train_nonbranch__victim_nonbranch`
- This case is only a sanity/control case. The probe path is the victim's architectural path, so it cannot prove transient execution.

### 2) IF-screening-valid cases

- `train_nonbranch__victim_direct`
- `train_nonbranch__victim_indirect`
- `train_nonbranch__victim_conditional`
- `train_nonbranch__victim_ret`
- These are the cleanest IF-only cases in the current matrix because the probe path is the victim fall-through after a taken control-flow instruction, so it is architecturally dead.

### 3) Coarse-screen-only cases

- All cases with direct/indirect/conditional/ret training currently probe the training-side target/return-site.
- That is acceptable for coarse screening, but not paper-faithful proof, because the correct layout for PC-relative cases should use mirrored `C'`.

## Candidate Status After Rechecking

If we combine the earlier on/off firmware check with this rerun, only two combinations are still worth rewriting as case-specific experiments:

1. `train_conditional__victim_conditional`
2. `train_ret__victim_conditional`

Everything else should be treated either as control/sanity or as a coarse screening artifact, not as evidence of transient execution.
