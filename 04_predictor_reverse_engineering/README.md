# 04 Predictor Reverse Engineering

This workspace is now split by structure so that one directory only serves one reverse-engineering topic.

## Layout

- `btb/`: BTB-only experiments, scripts, and kernel helpers
- `bht/`: BHT-only experiments and generators
- `ibp/`: indirect-branch predictor experiments and generators
- `ifu/`: IFU / I-cache microbenchmarks
- `demo/`: small standalone explanatory demos
- `common/`: shared headers/helpers used by the stage-04 code
- `docs/`: cross-structure notes and writeups
- `results/`: experiment outputs

## Active BHT binaries

- `bin/exp_bht_selector_alias_v1`
  - Tests the **selector array** hypothesis
  - Alias candidate is chosen by a configurable PC stride (`64` or `128` stubs are the main hypotheses)
  - Control candidate keeps the same `pc[6:3]` but avoids selector aliasing

- `bin/exp_bht_predictor_fixedghr_v1`
  - Tests the **predict array** hypothesis under fixed history
  - Alias candidate preserves the same `pc[6:3]`
  - Control candidate changes `pc[6:3]`

- `bin/exp_bht_selector_perf_v1` / `bin/exp_bht_predictor_perf_v1`
  - PMU-backed versions of the selector / predictor experiments
  - Use branch-mispredict-related counters to distinguish real effects from tiny timing noise

## Build

On the TH1520 board:

```bash
cd <repo_root>/04_predictor_reverse_engineering
make
```

## Suggested BHT commands on board

```bash
./bin/exp_bht_selector_alias_v1 64 500 32 64 64
./bin/exp_bht_selector_alias_v1 128 500 32 64 64
./bin/exp_bht_predictor_fixedghr_v1 4 500 32 64 64 8
./bin/exp_bht_selector_perf_v1 128 80 32 64 64
./bin/exp_bht_predictor_perf_v1 4 80 32 64 64 8
./bht/scripts/run_bht_round_v1.sh
```
