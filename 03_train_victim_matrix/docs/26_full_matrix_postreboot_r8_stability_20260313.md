# Full Matrix Post-Reboot R8 Stability (2026-03-13)

## Run
Command:
- `bash 03_train_victim_matrix/scripts/run_full_if_matrix_sweep.sh lab-riscv full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_r8 24 6 1024 128 8 auto`

Outputs:
- Sweep summary CSV:
  - `03_train_victim_matrix/results/full_if_matrix_20260309/summary/full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_r8_summary.csv`
- Sweep summary MD:
  - `03_train_victim_matrix/results/full_if_matrix_20260309/summary/full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_r8_summary.md`
- Per-round stability CSV (new):
  - `03_train_victim_matrix/results/full_if_matrix_20260309/summary/full_if_matrix_screen_20260313_nowp_noprefetch_postreboot_r8_delta_stability.csv`

## Key Findings
Using the 8-round means (`delta_control_minus_attack`):
- strongest positive:
  - `train_direct__victim_conditional`: `+2.5938`
  - `train_nonbranch__victim_ret`: `+1.8854`
  - `train_nonbranch__victim_indirect`: `+1.6198`
  - `train_nonbranch__victim_direct`: `+1.5781`
- most negative:
  - `train_ret__victim_conditional`: `-1.4375`
  - `train_ret__victim_indirect`: `-0.8438`

## Stability Note
Per-round spread remains large (typical std around `2.8~4.8` cycles), and many cases show mixed sign across rounds.
This means current IF-only timing signal is still weak/noisy for hard claims at this parameter set.

## Practical Interpretation
- The matrix still shows some bias for a few combinations, but not robustly separated from noise.
- For next validation stage, increase separation instead of only adding rounds:
  - larger probe body,
  - stronger icache prep/eviction stress,
  - fixed core affinity + background load control,
  - add perf-based frontend counters if available.
