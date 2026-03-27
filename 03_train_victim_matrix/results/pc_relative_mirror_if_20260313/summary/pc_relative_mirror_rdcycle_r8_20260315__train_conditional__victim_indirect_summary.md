# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_conditional__victim_indirect

## Meta

- g_sink: `220225072`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `Probe mirrored C' at victim-relative displacement matching training C; A->C=4036 bytes, B->C'=4036 bytes`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is taken `beq zero, zero, C`; probe mirrored C' at the same PC-relative displacement from B`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim entry prepares `t0`; source B is the final `jalr x0, t0, 0`; probe the mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `12`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x1b000`
- train_source: `0x1403c`
- victim_arch_target: `0x1a048`
- victim_entry_exec: `0x1a000`
- victim_source: `0x1a03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_indirect | 8 | 1165826.122396 | 1165153.252604 | 672.869792 | 866.697917 | 751.666667 | 1889.112084 | 5 | 3 | -127.125000 | -335.500000 | 2/6 | 0.999423 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 12.395833 | 19.031250 | -6.635417 | 0.000000 | -5.527778 | 33.830894 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.165845 |
| branches | 8 | 194.479167 | 405.906250 | -211.427083 | 0.000000 | -192.375000 | 522.870774 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.668749 |
| cpu_cycles | 8 | 9560.697917 | 18165.354167 | -8604.656250 | 0.000000 | -7251.472222 | 27686.081463 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 1.189763 |
| instructions | 8 | 1657.760417 | 3645.541667 | -1987.781250 | 0.000000 | -1492.861111 | 4964.011522 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.862507 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
