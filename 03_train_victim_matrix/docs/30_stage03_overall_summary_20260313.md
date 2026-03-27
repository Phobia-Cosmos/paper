# Stage-03 Overall Summary (2026-03-13)

## Research Goal

Stage 03 is the RISC-V/C910 train-victim screening stage for Phantom-style branch-source confusion.

Current scope:
1. build IF-side observation first;
2. enumerate train/victim type combinations;
3. identify only stable candidates worth rewriting into stronger experiments.

This stage does **not** yet prove Phantom on C910. It is an IF-screening stage.

## Core Design Method

### 1. Observation channel

Current primary channel is IF-side I-cache timing:
- cold probe target with `/dev/cache_ops` + `ICACHE.IALL`
- execute control / attack
- time a probe code region
- compare `control` vs `attack`

Because PMU/perf support on this board is not trustworthy enough, the primary timing backend is:
- `rdtime`

### 2. Address/layout rules

The recurring layout rules are:
- train source and victim source aligned in low 12 VA bits first;
- source instruction placed near cache-line offset `60`;
- probe block separated into its own executable region;
- for non-branch training, probe the victim fall-through path;
- for direct/conditional training, current matrix uses a simplified training-side target probe;
- for ret training, probe the return-site continuation.

Important limitation:
- the current unified matrix is good for screening, but for direct/conditional training it is not yet fully paper-faithful because it does not always use mirrored `C'`.

### 3. Robust statistics

Because simple means were repeatedly polluted by rare long-tail rounds, later summaries were upgraded to record:
- `delta_mean`
- `delta_median`
- `delta_trimmed_mean`
- `delta_stddev`
- `delta_pos_rounds`
- `delta_neg_rounds`

From this point onward, `delta_median` is the primary signal and plain mean is secondary.

## Experiment Sequence And Results

### Phase A: Instruction taxonomy and single-case IF trace

Covered in:
- `13_riscv_standard_branch_instructions_and_icache_trace.md`
- （早期单 case 记录已在清理时删除，只保留当前仍需要的分类文档和阶段总结）

Main outcome:
1. standard RISC-V control-flow instructions were reduced to:
   - conditional direct: `BEQ/BNE/BLT/BGE/BLTU/BGEU`
   - direct unconditional: `JAL`
   - indirect unconditional: `JALR`
2. early same-source tests showed only weak hints:
   - `JALR` had weak positive direction once under `MHCR=0x17f`
   - that hint disappeared or inverted after follow-up and firmware comparison
3. after moving to a more Figure-5A-like mirrored layout, the large earlier effects collapsed toward noise

Conclusion of Phase A:
- IF-side timing path works technically,
- but no strong single-case evidence was established.

### Phase B: 25-case unified screening matrix

Covered in:
- `21_shortlist_fw_ab_compare_20260309.md`
- `22_experiment_design_corrections_20260313.md`
- `23_full_matrix_rerun_and_validity_20260313.md`

What was built:
- full `5 x 5` matrix:
  - train: `nonbranch/direct/indirect/conditional/ret`
  - victim: `nonbranch/direct/indirect/conditional/ret`

Key findings:
1. the matrix is useful as a coarse screening tool;
2. the first small-sample run produced several apparently positive cases;
3. larger-sample retests removed most of them;
4. firmware A/B (`0x17f` vs `0x10f`) did not cleanly validate any shortlisted case;
5. method review showed that most current matrix cases are only `coarse_screen_only`, not proof-quality.

Most important methodological correction:
- only `train_nonbranch -> victim_branch_like` cases are naturally closest to IF-screen-valid in the current matrix because the probe is the victim fall-through, i.e. an architecturally dead path.

Conclusion of Phase B:
- no clean IF-side Phantom candidate survived deep retest + firmware A/B check.

### Phase C: Firmware-side cleanup and repeated stability campaigns

Covered in:
- `25_postreboot_recovery_and_matrix_20260313.md`
- `26_full_matrix_postreboot_r8_stability_20260313.md`
- `27_robust_summary_and_focus_hi_20260313.md`
- `28_focus_campaign_repeated_validation_20260313.md`
- `29_three_campaign_stability_conclusion_20260313.md`

Firmware-side work:
1. predictor-on baseline:
   - `MHCR=0x17f`
2. reduced predictor firmware:
   - `MHCR=0x10f`
3. later OpenSBI modification:
   - kept `MHCR=0x17f`
   - explicitly cleared known frontend helper bits in `MHINT`
   - observed transition:
     - before: `mhint=0x66e30c [iwpe=0 lpe=0 dpld=1 ipld=1 l2pld=1]`
     - after : `mhint=0x66620c [iwpe=0 lpe=0 dpld=1 ipld=0 l2pld=0]`
   - purpose: reduce I-side prefetch contamination

Repeated campaign results:
1. `focus_stability_20260313_r8x5`
   - only `train_nonbranch__victim_ret` looked weak-positive
2. `focus_stability_20260313_r12x3`
   - that same case flipped negative / non-stable
3. `focus_stability_20260313_probe32_r8x3`
   - larger probe reduced outliers substantially
   - but still did not produce a cross-campaign stable-positive case

Final campaign outcome:
- no case stayed positive across all repeated campaigns on `delta_median`

## Current Best Summary

What we have established:
1. the stage-03 infrastructure is complete enough to run controlled repeated IF-screening experiments on C910;
2. the board can run fixed-address train/victim binaries, I-cache invalidation, repeated batch campaigns, and firmware-side predictor/prefetch variants;
3. IF-only timing on this platform is highly noise-sensitive and easy to misread if plain mean is used.

What we have not established:
1. no train/victim combination has yet shown stable, repeated, cross-configuration positive IF evidence;
2. therefore we do not currently have proof that RISC-V/C910 supports a practical Phantom-style source-confusion primitive from this IF channel alone.

## Practical Conclusion

The correct current conclusion is:

- Stage 03 successfully built the screening framework.
- Stage 03 did **not** yet find a reproducible IF-only Phantom point on C910.
- The next validation step should be candidate-specific experiments with:
  1. proper positive/negative training controls;
  2. mirrored `C'` layout for direct/conditional cases;
  3. stronger observation channels, preferably decode or execute, not IF-only timing alone.
