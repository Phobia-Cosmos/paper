# Summary: if25_rdcycle_r4_20260316__train_nonbranch__victim_ret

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
| train_nonbranch__victim_ret | 4 | 1127952.848958 | 1128638.151042 | -685.302084 | -1002.697917 | -685.302084 | 2784.254313 | 1 | 3 | -531.250000 | -606.000000 | 2/2 | 1.000617 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 20.041667 | 10.250000 | 9.791667 | 17.833333 | 9.791667 | 33.726303 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 563.729167 | 114.041667 | 449.687500 | 537.375000 | 449.687500 | 697.691472 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 41982.437500 | 9952.354167 | 32030.083333 | 45999.125000 | 32030.083333 | 43531.431133 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 7088.625000 | 2502.687500 | 4585.937500 | 4925.666667 | 4585.937500 | 10671.313997 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
