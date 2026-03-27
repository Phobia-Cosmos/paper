# Summary: full_if_matrix_rdcycle_r8_20260315__train_indirect__victim_nonbranch

## Meta

- g_sink: `90819608`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With indirect training, probe the training indirect target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jalr x0, t0, 0`; probe the training indirect target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-12348`
- warmup: `8`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_nonbranch | 8 | 1135021.778646 | 1133579.830729 | 1441.947917 | 1370.239583 | 1449.958333 | 2341.546032 | 6 | 2 | 2855.750000 | 1925.000000 | 7/1 | 0.998744 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 17.739583 | 23.145833 | -5.406250 | -12.166666 | -6.902778 | 29.122181 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.352340 |
| branches | 8 | 373.364583 | 384.906250 | -11.541667 | -107.166667 | 6.361111 | 363.892038 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.533232 |
| cpu_cycles | 8 | 19177.000000 | 12459.864583 | 6717.135417 | 5731.416667 | 6238.125000 | 13707.267609 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.679323 |
| instructions | 8 | 3296.062500 | 3430.770833 | -134.708333 | -1419.125000 | -226.708333 | 3335.107835 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.565698 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
