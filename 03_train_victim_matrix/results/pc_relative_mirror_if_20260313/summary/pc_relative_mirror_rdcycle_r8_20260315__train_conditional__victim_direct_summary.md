# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_conditional__victim_direct

## Meta

- g_sink: `204707888`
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
- train_note: `Training source is taken `beq zero, zero, C`; probe mirrored C' at the same PC-relative displacement from B`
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
- train_source: `0x1403c`
- victim_arch_target: `0x1807c`
- victim_source: `0x1803c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_direct | 8 | 1144204.226562 | 1144827.244792 | -623.018229 | -804.218750 | -589.500000 | 1747.193719 | 3 | 5 | 552.500000 | 210.500000 | 5/3 | 1.000552 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 7.572917 | 24.791667 | -17.218750 | -24.000000 | -19.444444 | 34.117901 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 146.364583 | 323.291667 | -176.927083 | -311.750000 | -270.291667 | 535.472180 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 13958.937500 | 22156.177083 | -8197.239583 | 86.666667 | -6530.000000 | 26383.462272 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.361982 |
| instructions | 8 | 2137.447917 | 2840.645833 | -703.197917 | 0.000000 | -1271.250000 | 4605.437347 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.095401 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
