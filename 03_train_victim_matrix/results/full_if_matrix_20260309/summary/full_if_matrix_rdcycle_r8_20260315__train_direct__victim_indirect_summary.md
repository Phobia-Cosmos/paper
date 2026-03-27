# Summary: full_if_matrix_rdcycle_r8_20260315__train_direct__victim_indirect

## Meta

- g_sink: `29704240`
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
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-41020`
- warmup: `8`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_indirect | 8 | 1150254.364583 | 1151469.171875 | -1214.807292 | -1117.885417 | -1020.552083 | 2853.199865 | 2 | 6 | 1136.875000 | 1518.000000 | 6/2 | 1.001088 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 24.718750 | 0.000000 | 24.718750 | 23.791667 | 24.430556 | 24.740070 | 4 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 293.937500 | 0.000000 | 293.937500 | 244.375000 | 276.750000 | 300.914436 | 4 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 10566.770833 | 13358.531250 | -2791.760417 | 0.000000 | 707.041667 | 25637.762118 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.194906 |
| instructions | 8 | 2532.416667 | 1735.312500 | 797.104167 | 2008.958333 | 1202.319444 | 4972.538164 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
