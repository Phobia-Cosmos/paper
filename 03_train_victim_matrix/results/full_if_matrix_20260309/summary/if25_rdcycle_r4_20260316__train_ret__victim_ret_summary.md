# Summary: if25_rdcycle_r4_20260316__train_ret__victim_ret

## Meta

- g_sink: `117334832`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `272`
- probe_note: `With ret training, probe the training return-site continuation from the call/return pair`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a `ret`; probe the training return-site continuation`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-36916`
- warmup: `8`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_ret | 4 | 1144968.432292 | 1143731.114583 | 1237.317708 | 776.010417 | 1237.317708 | 1891.767863 | 3 | 1 | -391.500000 | -285.000000 | 2/2 | 0.998906 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 11.125000 | 18.270833 | -7.145833 | -10.208334 | -7.145833 | 27.369157 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.693840 |
| branches | 4 | 239.750000 | 345.166667 | -105.416667 | -164.541667 | -105.416667 | 604.000883 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 9050.979167 | 20389.562500 | -11338.583333 | -11796.333333 | -11338.583333 | 30987.701215 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 2202.895833 | 3112.645834 | -909.750000 | -1635.333334 | -909.750000 | 5596.620190 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
