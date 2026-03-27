# Robust Summary Upgrade and Focus-Hi Results (2026-03-13)

## What Changed

To avoid single-round outliers dominating conclusions, summary logic was upgraded:

1. `scripts/summarize_branch_icache_trace.py`
   - Added robust fields per case:
   - `delta_median`
   - `delta_trimmed_mean` (20% trim for n>=5)
   - `delta_stddev`
   - `delta_min`, `delta_max`
   - `delta_pos_rounds`, `delta_neg_rounds`
2. `scripts/summarize_full_if_matrix_sweep.py`
   - Switched to `DictReader` for compatibility with both old/new per-case summary CSV.
   - Added robust fields to sweep output.
   - Default sweep ranking now uses `delta_median`.
3. `scripts/compare_shortlisted_if_batches.py`
   - Added robust compare columns:
   - `delta_median`, `delta_trimmed_mean`, `delta_stddev`, `pos/neg rounds`
   - kept legacy mean-delta fields for backward readability.

## Recomputed Artifacts

Recomputed per-case summaries for:
- `full_if_matrix_screen_20260313_current`
- `full_if_matrix_screen_20260313_nowp_noprefetch_stable`
- `full_if_matrix_screen_20260313_nowp_noprefetch_postreboot`
- `full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_r8`

Recomputed sweep summaries for same tags:
- `..._summary.csv`
- `..._summary.md`

## Focus-Hi Run

Run parameters (6 selected cases):
- `samples=96`, `warmup=12`, `train_reps=4096`, `scenario_reps=512`, `rounds=6`
- prefix: `if_focus_hi_20260313`

Key observation after robust aggregation:
- Large `delta_mean` values were caused by rare huge outlier rounds (around +/-1500 cycles).
- `delta_median` for all 6 focus cases is small negative (about `-2.98` to `-8.43`), i.e. no stable positive IF signal under this setup.

Examples:
- `train_direct__victim_conditional`: mean `+252.69`, median `-4.53`, pos/neg `1/5`
- `train_nonbranch__victim_conditional`: mean `+248.01`, median `-2.98`, pos/neg `1/5`
- `train_nonbranch__victim_ret`: mean `-523.18`, median `-8.43`, pos/neg `0/6`

## Interpretation

At current measurement settings, IF-only timing signal remains sensitive to occasional extreme perturbations.
For decision-making and attack-path gating, `delta_median`/`trimmed_mean` should be treated as primary signal and `delta_mean` as secondary.
