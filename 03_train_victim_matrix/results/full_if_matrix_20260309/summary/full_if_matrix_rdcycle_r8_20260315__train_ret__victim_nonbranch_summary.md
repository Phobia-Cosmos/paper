# Summary: full_if_matrix_rdcycle_r8_20260315__train_ret__victim_nonbranch

## Meta

- g_sink: `93221656`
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
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-8244`
- warmup: `8`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_nonbranch | 8 | 1134626.484375 | 1136517.468750 | -1890.984375 | -2906.197917 | -2520.562500 | 3888.132789 | 2 | 6 | -1470.125000 | -1112.000000 | 3/5 | 1.001608 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 13.833333 | 14.875000 | -1.041667 | 0.208334 | 0.305556 | 24.728175 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.827143 |
| branches | 8 | 125.968750 | 234.947917 | -108.979167 | 0.000000 | -82.069444 | 357.497438 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.059620 |
| cpu_cycles | 8 | 10293.989583 | 17614.802083 | -7320.812500 | 603.125000 | -3733.333333 | 22097.542254 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.191922 |
| instructions | 8 | 1820.479167 | 4581.416667 | -2760.937500 | -1858.750000 | -1869.277778 | 5112.318865 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.173961 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
