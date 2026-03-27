# Summary: mirror_direct_mhintoff_20260318__train_direct__victim_indirect

## Meta

- g_sink: `390770224`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `Probe mirrored C' at victim-relative displacement matching training C; A->C=4036 bytes, B->C'=4036 bytes`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, C`; probe mirrored C' at the same PC-relative displacement from B`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim entry prepares `t0`; source B is the final `jalr x0, t0, 0`; probe the mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `12`
- victim_to_probe_bytes: `4036`
- warmup: `12`

## Address Layout

- probe_target: `0x1b000`
- train_source: `0x1203c`
- victim_arch_target: `0x1a048`
- victim_entry_exec: `0x1a000`
- victim_source: `0x1a03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_indirect | 8 | 1145014.494141 | 1143247.689453 | 1766.804688 | 2260.742188 | 1761.348958 | 1673.249638 | 6 | 2 | 684.125000 | 388.500000 | 6/2 | 0.998459 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 17.041667 | 17.979167 | -0.937500 | 0.000000 | -1.791667 | 31.477940 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.104309 |
| branches | 8 | 321.739583 | 393.052083 | -71.312500 | -32.708334 | -68.013889 | 397.940082 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.448208 |
| cpu_cycles | 8 | 11686.583333 | 17577.229167 | -5890.645833 | -2822.208334 | -6156.763889 | 18630.305768 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.212431 |
| instructions | 8 | 2903.083333 | 3451.739583 | -548.656250 | -184.791666 | -353.194444 | 3761.195348 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.417997 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
