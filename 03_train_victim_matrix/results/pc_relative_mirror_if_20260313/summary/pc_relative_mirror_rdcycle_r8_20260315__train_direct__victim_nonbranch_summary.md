# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_direct__victim_nonbranch

## Meta

- g_sink: `134466656`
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
- victim_note: `Victim source B is a non-branch; the next instruction escapes before C' so the mirror target stays architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `16`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1203c`
- victim_arch_target: `0x1604c`
- victim_source: `0x1603c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_nonbranch | 8 | 1138111.729167 | 1248680.320312 | -110568.591146 | -1744.979167 | -1804.704861 | 288608.413368 | 2 | 6 | -175.625000 | -67.000000 | 4/4 | 1.098164 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 32.187500 | 26.885417 | 5.302083 | 13.166666 | 8.930555 | 43.461907 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.705191 |
| branches | 8 | 317.229167 | 378.708333 | -61.479167 | 29.875000 | -4.222222 | 614.337091 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.392466 |
| cpu_cycles | 8 | 10196.562500 | 16493.552083 | -6296.989583 | -8780.000000 | -5371.513889 | 23731.272288 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.459815 |
| instructions | 8 | 2487.281250 | 4080.406250 | -1593.125000 | -1889.041667 | -1315.875000 | 5669.282130 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.426322 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
