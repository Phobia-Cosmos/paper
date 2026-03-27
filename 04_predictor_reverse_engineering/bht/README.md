# BHT

This directory only contains BHT-specific material:

- `src/exp_bht_selector_alias_v1.c`: selector-array PC-index validation
- `src/exp_bht_predictor_fixedghr_v1.c`: fixed-history predictor-array overwrite test
- `src/bht_common.h`: shared helpers and branch-PC decoding
- `scripts/gen_bht_stubs.py`: generates conditional-branch stubs with controlled branch offsets
- `scripts/run_bht_round_v1.sh`: quick board-side BHT round
- `src/exp_bht_selector_perf_v1.c`: selector-array validation with PMU counters
- `src/exp_bht_predictor_perf_v1.c`: fixed-history predictor validation with PMU counters
- `src/exp_bht_selector_workload_v1.c`: selector workload-only binary for external `perf stat`
- `src/exp_bht_predictor_workload_v1.c`: predictor workload-only binary for external `perf stat`
