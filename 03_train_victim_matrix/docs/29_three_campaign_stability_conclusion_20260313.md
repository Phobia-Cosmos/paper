# Three-Campaign Stability Conclusion (2026-03-13)

## Campaign Set

This document consolidates three repeated campaigns for the same 8 focus cases:

1. `focus_stability_20260313_r8x5`
   - rounds per batch: 8
   - batches: 5
2. `focus_stability_20260313_r12x3`
   - rounds per batch: 12
   - batches: 3
3. `focus_stability_20260313_probe32_r8x3`
   - rounds per batch: 8
   - batches: 3
   - build flag: `-DPROBE_BODY_GROUPS=32`

The probe32 campaign had one early interruption (`No route to host`) and was fully rerun with the same tag to ensure complete data.

## Consolidated Compare

Comparison file:
- `results/full_if_matrix_20260309/summary/focus_stability_20260313_3campaign_compare.csv`
- outlier report:
  - `results/full_if_matrix_20260309/summary/focus_stability_20260313_outlier_report.csv`

Per-campaign summaries:
- `.../focus_stability_20260313_r8x5_campaign_summary.csv`
- `.../focus_stability_20260313_r12x3_campaign_summary.csv`
- `.../focus_stability_20260313_probe32_r8x3_campaign_summary.csv`

## Final Result

No focus case stayed positive across all three campaigns on `delta_median`.

In particular:
1. `train_nonbranch__victim_ret` looked weak-positive in `r8x5`, but flipped negative in both follow-up campaigns.
2. Increasing probe region (`PROBE_BODY_GROUPS=32`) did not produce a cross-campaign stable-positive point.
3. Most cases still show sign flips across reruns, so current IF-only channel remains too noisy for strong candidate confirmation.

## Practical Gate for Next Tests

Treat a case as actionable only when:
1. `delta_median > 0` in all campaigns tested,
2. positive-batch ratio >= 70% per campaign,
3. no sign flip under probe-size change.

At this stage, no case passes these three gates.

## Outlier Note

Outlier report shows that extreme rounds (`|delta| > 500`) are rare and concentrated in the first two campaigns:

1. `r8x5`: mainly `train_direct__victim_direct` and `train_ret__victim_conditional`.
2. `r12x3`: isolated outliers in three cases.
3. `probe32_r8x3`: no `|delta| > 20` outliers in this focus set.

So probe-size increase improves robustness against extreme spikes, but it still does not create a cross-campaign stable-positive case.
