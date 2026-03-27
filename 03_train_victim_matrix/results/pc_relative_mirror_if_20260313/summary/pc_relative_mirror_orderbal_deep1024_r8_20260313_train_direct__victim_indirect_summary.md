# Summary: pc_relative_mirror_orderbal_deep1024_r8_20260313_train_direct__victim_indirect

## Meta

- g_sink: `574185008`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `Probe mirrored C' at victim-relative displacement matching training C; A->C=4036 bytes, B->C'=4036 bytes`
- samples: `24`
- scenario_reps: `1024`
- timer_backend: `rdtime`
- timer_request: `rdtime`
- train_note: `Training source is `jal x0, C`; probe mirrored C' at the same PC-relative displacement from B`
- train_reps: `1024`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim entry prepares `t0`; source B is the final `jalr x0, t0, 0`; probe the mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `12`
- victim_to_probe_bytes: `4036`
- warmup: `6`

## Address Layout

- probe_target: `0x1b000`
- train_source: `0x1203c`
- victim_arch_target: `0x1a048`
- victim_entry_exec: `0x1a000`
- victim_source: `0x1a03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_indirect | 8 | 7602.947917 | 8377.947916 | -775.000000 | 28.458334 | 27.215278 | 2133.255378 | 7 | 1 | 37.250000 | 45.500000 | 8/0 | 1.105029 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 31.010417 | 31.031250 | -0.020833 | 0.000000 | -0.013889 | 0.069096 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 1.000673 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
