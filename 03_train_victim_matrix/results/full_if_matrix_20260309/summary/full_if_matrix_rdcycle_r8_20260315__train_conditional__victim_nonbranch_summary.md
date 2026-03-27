# Summary: full_if_matrix_rdcycle_r8_20260315__train_conditional__victim_nonbranch

## Meta

- g_sink: `61934616`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; probe the training conditional target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-20540`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_nonbranch | 8 | 1139470.307292 | 1139701.914062 | -231.606771 | -1197.114583 | -913.979167 | 4058.887912 | 3 | 5 | 278.125000 | -432.000000 | 3/5 | 1.000306 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 8.906250 | 11.583333 | -2.677083 | 0.000000 | -0.069445 | 7.882100 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.243617 |
| branches | 8 | 316.739583 | 100.656250 | 216.083333 | 138.875000 | 173.125000 | 242.171334 | 4 | 0 | 0.000000 | 0.000000 | 0/0 | 0.164107 |
| cpu_cycles | 8 | 15647.177083 | 15759.031250 | -111.854167 | 13884.458333 | 3397.069445 | 29450.077021 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.083901 |
| instructions | 8 | 2951.125000 | 2370.937500 | 580.187500 | 1288.333333 | 740.611111 | 4625.167197 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.133377 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
