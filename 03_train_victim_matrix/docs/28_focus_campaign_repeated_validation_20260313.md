# Focus Campaign Repeated Validation (2026-03-13)

## Goal

Run repeated multi-batch tests and keep all raw outputs to check whether candidate train/victim points remain stable across reruns.

## Campaigns Executed

1. Campaign A
   - tag: `focus_stability_20260313_r8x5`
   - parameters: `samples=48`, `warmup=8`, `train_reps=2048`, `scenario_reps=256`, `rounds=8`, `batches=5`
   - summary:
     - `results/full_if_matrix_20260309/summary/focus_stability_20260313_r8x5_campaign_summary.csv`
     - `results/full_if_matrix_20260309/summary/focus_stability_20260313_r8x5_campaign_summary.md`

2. Campaign B (confirmation with higher per-batch rounds)
   - tag: `focus_stability_20260313_r12x3`
   - parameters: `samples=48`, `warmup=8`, `train_reps=2048`, `scenario_reps=256`, `rounds=12`, `batches=3`
   - summary:
     - `results/full_if_matrix_20260309/summary/focus_stability_20260313_r12x3_campaign_summary.csv`
     - `results/full_if_matrix_20260309/summary/focus_stability_20260313_r12x3_campaign_summary.md`

3. A/B comparison table
   - `results/full_if_matrix_20260309/summary/focus_stability_20260313_campaign_compare.csv`

All per-batch raw/summary files were preserved under:
- `results/full_if_matrix_20260309/raw/focus_stability_20260313_r8x5_b*__*`
- `results/full_if_matrix_20260309/raw/focus_stability_20260313_r12x3_b*__*`
- matching per-case summaries in `results/full_if_matrix_20260309/summary/`

## Findings

1. In Campaign A, only `train_nonbranch__victim_ret` was flagged stable-positive:
   - median of batch medians: `+0.8541665`
   - positive/negative batches: `4/1`

2. In Campaign B (higher rounds), that same case turned non-stable:
   - median of batch medians: `-0.4375`
   - positive/negative batches: `1/2`

3. Current conclusion:
   - no case remained stable-positive across both repeated campaigns.
   - most observed effects are small and sign-flipping across reruns.

## Issues Observed

1. Mean delta is still sensitive to occasional extreme rounds.
2. Median/trimmed metrics are more reliable for gating candidate points.
3. At current IF-only channel settings, signal-to-noise remains weak for firm point selection.

## Recommendation for Next Stage

Before declaring any RISC-V PHANTOM candidate point, require:
1. cross-campaign consistency on `delta_median` sign;
2. positive batches ratio >= 70%;
3. repetition under at least two parameter sets (already started here, but no point passed both).
