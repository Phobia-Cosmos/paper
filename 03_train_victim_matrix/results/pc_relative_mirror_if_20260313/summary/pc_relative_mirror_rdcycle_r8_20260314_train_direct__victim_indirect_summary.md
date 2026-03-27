# Summary: pc_relative_mirror_rdcycle_r8_20260314_train_direct__victim_indirect

## Meta

- g_sink: `82786864`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `Probe mirrored C' at victim-relative displacement matching training C; A->C=4036 bytes, B->C'=4036 bytes`
- samples: `24`
- scenario_reps: `128`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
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
| train_direct__victim_indirect | 8 | 571258.166667 | 571654.942708 | -396.776042 | -571.479167 | -512.298611 | 2266.161636 | 3 | 5 | 717.125000 | 462.500000 | 6/2 | 1.000699 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 31.479167 | 9.864583 | 21.614583 | 32.708334 | 25.638889 | 32.504378 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.129279 |
| branches | 8 | 543.781250 | 241.781250 | 302.000000 | 373.333333 | 327.152778 | 450.800043 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.268166 |
| cpu_cycles | 8 | 18095.895833 | 12871.625000 | 5224.270834 | 8556.125000 | 6441.555556 | 19912.026089 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.295786 |
| instructions | 8 | 4726.302083 | 3131.572917 | 1594.729167 | 1709.791667 | 1617.347222 | 4613.646598 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.781407 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
