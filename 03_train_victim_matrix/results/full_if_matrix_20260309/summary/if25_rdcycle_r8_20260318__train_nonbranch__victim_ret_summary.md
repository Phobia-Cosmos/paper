# Summary: if25_rdcycle_r8_20260318__train_nonbranch__victim_ret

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
| train_nonbranch__victim_ret | 8 | 1121648.751953 | 1121048.929688 | 599.822266 | 299.078125 | 272.729167 | 1604.800936 | 5 | 3 | 409.625000 | 227.500000 | 4/4 | 0.999476 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 27.156250 | 11.822917 | 15.333333 | 24.750000 | 13.722222 | 39.893282 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 353.718750 | 297.427083 | 56.291667 | 99.333333 | 65.722222 | 580.371297 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.126090 |
| cpu_cycles | 8 | 8992.968750 | 17440.812500 | -8447.843750 | -6918.625000 | -8755.819444 | 23539.799406 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.149552 |
| instructions | 8 | 2873.291667 | 4399.635417 | -1526.343750 | -1487.416667 | -1559.694444 | 6181.523693 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.676890 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
