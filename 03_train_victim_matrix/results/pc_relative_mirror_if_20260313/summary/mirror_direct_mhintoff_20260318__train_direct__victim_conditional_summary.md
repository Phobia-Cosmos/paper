# Summary: mirror_direct_mhintoff_20260318__train_direct__victim_conditional

## Meta

- g_sink: `396142688`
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
- victim_note: `Victim source B is taken `beq zero, zero, arch_target`; architectural target is distinct from mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `64`
- victim_to_probe_bytes: `4036`
- warmup: `12`

## Address Layout

- probe_target: `0x1d000`
- train_source: `0x1203c`
- victim_arch_target: `0x1c07c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_conditional | 8 | 1160183.830078 | 1160017.869141 | 165.960938 | 449.562500 | 674.117188 | 3058.502475 | 5 | 3 | -439.250000 | 306.500000 | 4/4 | 0.999893 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 24.156250 | 21.458333 | 2.697917 | 12.625000 | 3.972222 | 32.620954 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.302175 |
| branches | 8 | 255.531250 | 311.062500 | -55.531250 | 13.375000 | -28.277778 | 369.395294 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.262471 |
| cpu_cycles | 8 | 14603.437500 | 16649.270833 | -2045.833334 | 6188.750000 | -99.638889 | 26615.453080 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.411181 |
| instructions | 8 | 3741.875000 | 2632.364583 | 1109.510417 | 1303.541667 | 1480.291667 | 4658.505197 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.248159 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
