# Summary: if25_rdcycle_r4_20260316__train_nonbranch__victim_nonbranch

## Meta

- g_sink: `154008600`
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
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4`
- warmup: `8`

## Address Layout

- probe_target: `0x1c040`
- train_source: `0x1303c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_nonbranch | 4 | 1099527.833333 | 1100697.520833 | -1169.687500 | -750.489583 | -1169.687500 | 866.713148 | 0 | 4 | -121.000000 | -219.500000 | 1/3 | 1.001064 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 12.083333 | 0.000000 | 12.083333 | 11.541666 | 12.083333 | 12.107591 | 2 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 603.500000 | 156.604167 | 446.895833 | 384.000000 | 446.895833 | 850.393188 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 35016.958333 | 12849.395833 | 22167.562500 | 37523.166667 | 22167.562500 | 45006.100562 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 7196.708333 | 1562.458333 | 5634.250000 | 6571.291666 | 5634.250000 | 7800.969124 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
