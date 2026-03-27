# Summary: if25_rdcycle_r8_20260318_repeat2__train_direct__victim_ret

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
| train_direct__victim_ret | 8 | 1147765.710938 | 1146007.671875 | 1758.039062 | 1996.484375 | 1391.177083 | 2648.991770 | 5 | 3 | 910.375000 | 684.500000 | 5/3 | 0.998452 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 17.739583 | 18.333333 | -0.593750 | 6.041666 | 0.583333 | 28.388012 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.573924 |
| branches | 8 | 359.968750 | 286.770833 | 73.197917 | 156.958334 | 99.958333 | 504.286236 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.430140 |
| cpu_cycles | 8 | 20203.156250 | 17850.843750 | 2352.312500 | 4595.875000 | 5410.347222 | 22991.213951 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 1.547806 |
| instructions | 8 | 5061.520833 | 3405.062500 | 1656.458333 | 2772.666667 | 2741.027778 | 5375.727561 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 1.076849 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
