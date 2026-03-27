# Summary: if25_rdcycle_r8_20260318_repeat2__train_nonbranch__victim_nonbranch

## Meta

- g_sink: `205530136`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With non-branch training, probe victim fall-through after the source instruction`
- samples: `64`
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
- warmup: `12`

## Address Layout

- probe_target: `0x1c040`
- train_source: `0x1303c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_nonbranch | 8 | 1114637.783203 | 1112995.966797 | 1641.816406 | 1141.609375 | 1469.414062 | 2333.852920 | 6 | 2 | 1886.000000 | 1573.500000 | 6/2 | 0.998495 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 21.208333 | 19.083333 | 2.125000 | 10.250000 | 3.791667 | 30.090373 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.395633 |
| branches | 8 | 254.760417 | 287.510417 | -32.750000 | -65.500000 | -37.930555 | 377.258597 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.673950 |
| cpu_cycles | 8 | 14845.156250 | 11846.708333 | 2998.447917 | 4529.166667 | 3573.500000 | 26664.087342 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 1.049840 |
| instructions | 8 | 3729.156250 | 2420.677083 | 1308.479167 | 1095.000000 | 764.680555 | 5317.866456 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.836094 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
