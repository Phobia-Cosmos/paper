# Summary: if25_rdcycle_r8_20260318__train_direct__victim_ret

## Meta

- g_sink: `52398640`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-57404`
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_ret | 8 | 1137668.197266 | 1137504.621094 | 163.576172 | 755.492188 | 312.007812 | 3248.550493 | 5 | 3 | 1374.750000 | 533.000000 | 6/2 | 0.999863 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 8.781250 | 10.947917 | -2.166667 | 0.000000 | -2.472222 | 28.384482 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 120.843750 | 99.312500 | 21.531250 | 0.000000 | -0.097222 | 332.984919 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 7461.322917 | 14038.395833 | -6577.072917 | -3691.250000 | -8087.861111 | 17725.170509 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.537542 |
| instructions | 8 | 1025.270833 | 1673.677083 | -648.406250 | 0.000000 | -710.972222 | 3708.776205 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
