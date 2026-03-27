# Summary: if25_rdcycle_r8_20260318__train_direct__victim_nonbranch

## Meta

- g_sink: `24074264`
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
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-28732`
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_nonbranch | 8 | 1133607.542969 | 1131179.148438 | 2428.394531 | 3101.226562 | 2651.054688 | 2140.178830 | 7 | 1 | 1876.875000 | 1709.500000 | 7/1 | 0.997875 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 33.135417 | 14.531250 | 18.604167 | 23.416666 | 19.833333 | 22.983491 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.414967 |
| branches | 8 | 388.729167 | 228.864583 | 159.864583 | 119.958333 | 133.388889 | 274.486155 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.457650 |
| cpu_cycles | 8 | 15523.937500 | 25739.020833 | -10215.083333 | -16332.500000 | -9752.583333 | 25195.546572 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 1.453946 |
| instructions | 8 | 4066.010417 | 5406.458333 | -1340.447917 | -3215.750000 | -1608.069444 | 5008.765408 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 1.484727 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
