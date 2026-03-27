# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_direct__victim_indirect

## Meta

- g_sink: `274488880`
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
- victim_note: `Victim entry prepares `t0`; source B is the final `jalr x0, t0, 0`; probe the mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `12`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x1b000`
- train_source: `0x1203c`
- victim_arch_target: `0x1a048`
- victim_entry_exec: `0x1a000`
- victim_source: `0x1a03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_indirect | 8 | 1162850.088542 | 1163210.033854 | -359.945313 | -611.666667 | -368.215278 | 1061.494392 | 3 | 5 | -216.125000 | 78.500000 | 4/4 | 1.000311 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 1.677083 | 12.364583 | -10.687500 | -6.958334 | -9.916667 | 16.171915 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 100.708333 | 286.822917 | -186.114583 | -125.833333 | -248.972222 | 435.741822 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.773016 |
| cpu_cycles | 8 | 7278.645833 | 20885.614583 | -13606.968750 | -12060.500000 | -13899.583333 | 24400.218720 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.230269 |
| instructions | 8 | 1698.822917 | 4400.510417 | -2701.687500 | -887.458333 | -2448.347222 | 5884.950239 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.110760 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
