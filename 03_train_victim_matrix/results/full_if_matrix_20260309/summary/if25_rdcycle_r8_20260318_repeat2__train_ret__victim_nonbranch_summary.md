# Summary: if25_rdcycle_r8_20260318_repeat2__train_ret__victim_nonbranch

## Meta

- g_sink: `131177240`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `272`
- probe_note: `With ret training, probe the training return-site continuation from the call/return pair`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a `ret`; probe the training return-site continuation`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-8244`
- warmup: `12`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_nonbranch | 8 | 1160894.621094 | 1159861.023438 | 1033.597656 | 678.601562 | 868.210938 | 2038.878984 | 4 | 4 | 1420.125000 | 767.500000 | 6/2 | 0.999054 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 34.958333 | 8.812500 | 26.145833 | 31.291666 | 27.194444 | 43.871157 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 317.197917 | 92.239583 | 224.958333 | 259.291667 | 265.041667 | 418.296610 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 18037.822917 | 15617.062500 | 2420.760417 | 1615.291667 | 3396.763889 | 14319.787129 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.461559 |
| instructions | 8 | 3524.750000 | 2414.531250 | 1110.218750 | 791.416667 | 1116.402778 | 3198.402193 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.328698 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
