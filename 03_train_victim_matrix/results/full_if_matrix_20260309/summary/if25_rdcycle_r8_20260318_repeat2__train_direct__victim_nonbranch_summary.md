# Summary: if25_rdcycle_r8_20260318_repeat2__train_direct__victim_nonbranch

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
| train_direct__victim_nonbranch | 8 | 1155718.697266 | 1154922.316406 | 796.380859 | 1711.179688 | 505.671875 | 4014.921003 | 5 | 3 | 1668.750000 | 2320.000000 | 5/3 | 0.999296 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 32.791667 | 11.989583 | 20.802083 | 28.083334 | 27.611111 | 28.826798 | 6 | 1 | 0.000000 | 0.000000 | 0/0 | 0.102612 |
| branches | 8 | 298.604167 | 320.822917 | -22.218750 | 115.000000 | -7.680556 | 431.411996 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.962347 |
| cpu_cycles | 8 | 13363.708333 | 18177.947917 | -4814.239583 | -6250.375000 | -5213.847222 | 27379.981772 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.351757 |
| instructions | 8 | 2296.062500 | 3753.875000 | -1457.812500 | 1054.375000 | -852.138889 | 5264.906365 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.375979 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
