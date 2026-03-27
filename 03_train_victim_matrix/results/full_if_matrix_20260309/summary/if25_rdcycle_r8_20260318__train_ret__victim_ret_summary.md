# Summary: if25_rdcycle_r8_20260318__train_ret__victim_ret

## Meta

- g_sink: `159363888`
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
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-36916`
- warmup: `12`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_ret | 8 | 1150772.933594 | 1151632.712891 | -859.779297 | 864.218750 | 681.312500 | 6206.075996 | 4 | 4 | -1219.125000 | 526.500000 | 5/3 | 1.000627 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 14.604167 | 11.979167 | 2.625000 | 0.000000 | 1.958333 | 31.144795 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 368.718750 | 175.083333 | 193.635417 | 282.875000 | 228.569445 | 451.178644 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.074739 |
| cpu_cycles | 8 | 22070.718750 | 12037.010417 | 10033.708333 | 14381.791667 | 13510.666667 | 17039.751135 | 7 | 1 | 0.000000 | 0.000000 | 0/0 | 0.295224 |
| instructions | 8 | 5131.781250 | 2225.968750 | 2905.812500 | 2833.875000 | 2829.597222 | 2332.262148 | 6 | 1 | 0.000000 | 0.000000 | 0/0 | 0.343508 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
