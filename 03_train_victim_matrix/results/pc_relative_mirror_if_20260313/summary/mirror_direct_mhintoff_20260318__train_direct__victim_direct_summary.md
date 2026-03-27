# Summary: mirror_direct_mhintoff_20260318__train_direct__victim_direct

## Meta

- g_sink: `276555824`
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
- victim_note: `Victim source B is `jal x0, arch_target`; its architectural target is deliberately different from mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `64`
- victim_to_probe_bytes: `4036`
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1203c`
- victim_arch_target: `0x1807c`
- victim_source: `0x1803c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_direct | 8 | 1172336.894531 | 1171631.072266 | 705.822266 | 757.265625 | 813.992188 | 1804.934008 | 5 | 3 | -79.375000 | 66.500000 | 5/3 | 0.999389 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 24.447917 | 15.052083 | 9.395833 | 23.708334 | 12.708333 | 31.550658 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.419764 |
| branches | 8 | 360.760417 | 177.312500 | 183.447917 | 197.791667 | 213.694444 | 403.771015 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.329268 |
| cpu_cycles | 8 | 15049.937500 | 12652.666667 | 2397.270833 | 2898.750000 | 6118.319444 | 22487.049421 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.573476 |
| instructions | 8 | 2962.020833 | 1466.312500 | 1495.708333 | 866.083333 | 1434.444444 | 3926.929841 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.360668 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
