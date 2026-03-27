# Summary: full_if_matrix_rdcycle_r8_20260315__train_direct__victim_direct

## Meta

- g_sink: `17145904`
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
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-32828`
- warmup: `8`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_direct | 8 | 1123778.757812 | 1123663.497396 | 115.260417 | 269.541667 | 246.767361 | 2937.714110 | 4 | 4 | 1342.000000 | 625.000000 | 5/3 | 0.999883 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 24.666667 | 24.562500 | 0.104167 | -12.041666 | -3.625000 | 43.838418 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.059536 |
| branches | 8 | 274.979167 | 366.822917 | -91.843750 | -141.291666 | -91.430556 | 618.330900 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.113625 |
| cpu_cycles | 8 | 21088.031250 | 14515.083333 | 6572.947917 | 16409.541667 | 9428.402778 | 25657.518691 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.336497 |
| instructions | 8 | 4289.687500 | 3804.145833 | 485.541667 | 1569.583333 | 789.666667 | 6169.262802 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.357664 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
