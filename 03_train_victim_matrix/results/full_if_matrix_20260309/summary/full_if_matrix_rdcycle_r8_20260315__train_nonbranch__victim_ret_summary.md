# Summary: full_if_matrix_rdcycle_r8_20260315__train_nonbranch__victim_ret

## Meta

- g_sink: `358179376`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With non-branch training, probe victim fall-through after the source instruction`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a non-branch at line offset 60; prediction hypothesis is straight-line fetch`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4`
- warmup: `8`

## Address Layout

- probe_target: `0x23040`
- train_source: `0x1303c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_ret | 8 | 1111797.510417 | 1110165.486979 | 1632.023438 | 1043.812500 | 1486.961805 | 3603.198304 | 4 | 4 | 1844.125000 | 1550.000000 | 6/2 | 0.998516 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 13.843750 | 24.718750 | -10.875000 | 0.000000 | -10.847222 | 45.616399 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 134.187500 | 391.697917 | -257.510417 | -340.916667 | -263.138889 | 553.405959 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 10745.739583 | 19025.750000 | -8280.010417 | -19618.666667 | -9770.916667 | 32536.072888 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 2719.166667 | 4127.458333 | -1408.291666 | -5813.041666 | -2335.708333 | 7440.457951 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
