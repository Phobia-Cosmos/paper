# Summary: full_if_matrix_rdcycle_r8_20260315__train_direct__victim_ret

## Meta

- g_sink: `43858480`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `48`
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
- warmup: `8`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_ret | 8 | 1151732.101562 | 1154495.096354 | -2762.994792 | -378.447917 | -744.059028 | 6346.156217 | 4 | 4 | -1208.500000 | 351.500000 | 4/4 | 1.002407 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 5.479167 | 7.666667 | -2.187500 | 0.000000 | -1.375000 | 7.639530 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.263389 |
| branches | 8 | 126.625000 | 230.177083 | -103.552083 | 0.000000 | -110.597222 | 537.573054 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 1.343536 |
| cpu_cycles | 8 | 9671.760417 | 22645.020833 | -12973.260417 | -13838.708334 | -12451.000000 | 28245.553363 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.138040 |
| instructions | 8 | 1028.583333 | 3887.322917 | -2858.739583 | -3318.041666 | -3379.583333 | 5663.078916 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
