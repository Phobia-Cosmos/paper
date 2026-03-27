# Summary: if25_rdcycle_r8_20260318_repeat2__train_nonbranch__victim_ret

## Meta

- g_sink: `485995056`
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
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4`
- warmup: `12`

## Address Layout

- probe_target: `0x23040`
- train_source: `0x1303c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_ret | 8 | 1126592.636719 | 1124617.867188 | 1974.769531 | 1283.359375 | 1564.552083 | 2585.101393 | 6 | 2 | 3143.375000 | 1214.500000 | 6/2 | 0.998255 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 19.531250 | 6.281250 | 13.250000 | 11.708334 | 9.777778 | 31.152124 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 320.520833 | 334.531250 | -14.010417 | -101.500000 | 1.888889 | 673.014685 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.209470 |
| cpu_cycles | 8 | 13491.395833 | 23086.770833 | -9595.375000 | -20189.375000 | -11750.069444 | 25055.560026 | 2 | 6 | 0.000000 | 0.000000 | 0/0 | 0.905684 |
| instructions | 8 | 2739.218750 | 4838.791667 | -2099.572917 | -4311.291667 | -2616.111111 | 6612.566471 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.685383 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
