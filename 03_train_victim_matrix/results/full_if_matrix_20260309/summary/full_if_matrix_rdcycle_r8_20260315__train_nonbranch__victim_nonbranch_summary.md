# Summary: full_if_matrix_rdcycle_r8_20260315__train_nonbranch__victim_nonbranch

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
| train_nonbranch__victim_nonbranch | 8 | 1122653.541667 | 1120822.536458 | 1831.005208 | 1151.885417 | 1278.347222 | 4024.624839 | 5 | 3 | 3547.750000 | 4618.500000 | 6/2 | 0.998326 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 24.291667 | 4.677083 | 19.614583 | 0.000000 | 18.694444 | 37.952614 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 229.197917 | 207.989583 | 21.208333 | 0.000000 | 76.597222 | 566.190673 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 18664.114583 | 8096.989583 | 10567.125000 | 24787.916667 | 12811.555556 | 27215.205193 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 2854.062500 | 1975.479167 | 878.583333 | 2007.000000 | 1509.333333 | 5655.033748 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
