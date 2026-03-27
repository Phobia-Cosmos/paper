# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_direct__victim_ret

## Meta

- g_sink: `409047088`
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
- train_note: `Training source is `jal x0, C`; probe mirrored C' at the same PC-relative displacement from B`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source B is `ret`; mirrored C' is never architecturally reached if the return executes normally`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x1f000`
- train_source: `0x1203c`
- victim_source: `0x1e03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_ret | 8 | 1153317.393229 | 1153772.364583 | -454.971354 | -84.895834 | -327.555556 | 1027.124369 | 4 | 4 | 2341.125000 | 821.000000 | 7/1 | 1.000381 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 4.343750 | 16.677083 | -12.333333 | -0.083334 | -7.986111 | 17.731553 | 0 | 4 | 0.000000 | 0.000000 | 0/0 | 0.125600 |
| branches | 8 | 148.812500 | 279.156250 | -130.343750 | 0.000000 | -126.986111 | 371.889270 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.121980 |
| cpu_cycles | 8 | 14981.520833 | 13681.791667 | 1299.729166 | 8689.958334 | 1601.569444 | 24566.983258 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.096212 |
| instructions | 8 | 1368.156250 | 3293.635417 | -1925.479167 | -1095.416667 | -2191.555556 | 4100.559798 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.103118 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
