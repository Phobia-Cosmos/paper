# Summary: full_if_matrix_rdcycle_r8_20260315__train_ret__victim_ret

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
| train_ret__victim_ret | 8 | 1144917.322917 | 1143231.901042 | 1685.421875 | 1933.322917 | 2032.680556 | 2690.865735 | 6 | 2 | 3280.750000 | 3653.000000 | 5/3 | 0.998542 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 6.083333 | 11.968750 | -5.885417 | 0.000000 | -5.916667 | 27.162223 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 59.947917 | 309.812500 | -249.864583 | -228.875000 | -295.930556 | 403.681644 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 5489.500000 | 19330.895833 | -13841.395833 | -19126.291667 | -16029.888889 | 20938.601221 | 1 | 5 | 0.000000 | 0.000000 | 0/0 | 0.208495 |
| instructions | 8 | 489.687500 | 2887.375000 | -2397.687500 | -1861.583333 | -2689.597222 | 3687.360804 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
