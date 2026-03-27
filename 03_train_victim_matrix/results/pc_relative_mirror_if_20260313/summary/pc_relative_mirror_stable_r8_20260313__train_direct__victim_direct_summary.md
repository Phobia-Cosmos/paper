# Summary: pc_relative_mirror_stable_r8_20260313__train_direct__victim_direct

## Meta

- g_sink: `54654000`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `Probe mirrored C' at victim-relative displacement matching training C; A->C=4036 bytes, B->C'=4036 bytes`
- samples: `24`
- scenario_reps: `128`
- timer_backend: `rdtime`
- timer_request: `rdtime`
- train_note: `Training source is `jal x0, C`; probe mirrored C' at the same PC-relative displacement from B`
- train_reps: `1024`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source B is `jal x0, arch_target`; its architectural target is deliberately different from mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `64`
- victim_to_probe_bytes: `4036`
- warmup: `6`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1203c`
- victim_arch_target: `0x1807c`
- victim_source: `0x1803c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_direct | 8 | 1025.807292 | 1022.161458 | 3.645833 | 2.500000 | 3.173611 | 4.836789 | 7 | 1 | 4.750000 | 3.000000 | 6/0 | 0.996539 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 31.020833 | 31.052083 | -0.031250 | -0.083333 | -0.055555 | 0.082680 | 1 | 5 | 0.000000 | 0.000000 | 0/0 | 1.001012 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
