# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_direct__victim_direct

## Meta

- g_sink: `207853616`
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
- victim_note: `Victim source B is `jal x0, arch_target`; its architectural target is deliberately different from mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `64`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1203c`
- victim_arch_target: `0x1807c`
- victim_source: `0x1803c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_direct | 8 | 1152026.080729 | 1152697.981771 | -671.901042 | -340.875000 | -316.677083 | 2247.314428 | 2 | 6 | 1102.625000 | 1097.000000 | 4/4 | 1.000551 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 14.739583 | 1.593750 | 13.145833 | 0.000000 | 12.069444 | 21.301194 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 166.093750 | 0.000000 | 166.093750 | 0.000000 | 116.513889 | 242.368061 | 3 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 8948.572917 | 0.000000 | 8948.572917 | 0.000000 | 7231.513889 | 11874.190088 | 3 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 1359.229167 | 0.000000 | 1359.229167 | 0.000000 | 883.458333 | 2086.967436 | 3 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
