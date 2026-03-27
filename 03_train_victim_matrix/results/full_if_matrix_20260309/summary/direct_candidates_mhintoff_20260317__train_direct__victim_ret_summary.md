# Summary: direct_candidates_mhintoff_20260317__train_direct__victim_ret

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
| train_direct__victim_ret | 6 | 1125709.395833 | 1122645.885417 | 3063.510417 | 3614.812500 | 3543.214844 | 2635.500121 | 5 | 1 | 1972.333333 | 2137.500000 | 5/1 | 0.997285 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 6 | 5.375000 | 13.180556 | -7.805556 | 0.000000 | -5.354167 | 20.682939 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.789954 |
| branches | 6 | 267.263889 | 264.513889 | 2.750000 | 5.458334 | -0.312500 | 418.529132 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.164047 |
| cpu_cycles | 6 | 19489.458333 | 15773.916667 | 3715.541667 | 14866.916667 | 11115.729167 | 30407.910244 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.148986 |
| instructions | 6 | 3707.986111 | 4292.236111 | -584.250000 | 64.416667 | 366.750000 | 6283.622085 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 1.828255 |
| l1i_read_access | 6 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 6 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
