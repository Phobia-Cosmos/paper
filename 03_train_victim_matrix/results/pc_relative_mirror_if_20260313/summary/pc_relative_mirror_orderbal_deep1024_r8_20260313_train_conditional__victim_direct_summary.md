# Summary: pc_relative_mirror_orderbal_deep1024_r8_20260313_train_conditional__victim_direct

## Meta

- g_sink: `458004528`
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
- train_note: `Training source is taken `beq zero, zero, C`; probe mirrored C' at the same PC-relative displacement from B`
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
- train_source: `0x1403c`
- victim_arch_target: `0x1807c`
- victim_source: `0x1803c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_direct | 8 | 7607.520834 | 8405.286458 | -797.765625 | -4.562500 | -6.111111 | 2102.321282 | 2 | 6 | -1.875000 | 0.500000 | 4/4 | 1.106314 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 31.020833 | 31.000000 | 0.020833 | 0.000000 | 0.013889 | 0.036084 | 2 | 0 | 0.000000 | 0.000000 | 0/0 | 0.999330 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
