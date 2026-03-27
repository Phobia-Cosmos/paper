# Summary: if25_rdcycle_r8_20260318__train_conditional__victim_nonbranch

## Meta

- g_sink: `88429592`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `64`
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
- warmup: `12`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_nonbranch | 8 | 1134238.494141 | 1133361.746094 | 876.748047 | 849.921875 | 722.695312 | 1991.516844 | 6 | 2 | 561.375000 | 69.000000 | 5/3 | 0.999238 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 18.489583 | 31.468750 | -12.979167 | -21.791667 | -14.569444 | 47.897020 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.051445 |
| branches | 8 | 363.395833 | 381.572917 | -18.177083 | -41.916666 | -24.666667 | 695.726617 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.051031 |
| cpu_cycles | 8 | 16510.885417 | 10719.375000 | 5791.510417 | 14736.333334 | 6916.333333 | 21743.651931 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.109554 |
| instructions | 8 | 3214.062500 | 2888.947917 | 325.114583 | 279.500000 | 521.750000 | 5738.002863 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.042723 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
