# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_direct__victim_conditional

## Meta

- g_sink: `496896096`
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
- victim_note: `Victim source B is taken `beq zero, zero, arch_target`; architectural target is distinct from mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `64`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x1d000`
- train_source: `0x1203c`
- victim_arch_target: `0x1c07c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_conditional | 8 | 1184194.028646 | 1185125.177083 | -931.148438 | -1485.083333 | -1231.284722 | 2277.223895 | 2 | 6 | -40.250000 | -746.000000 | 3/5 | 1.000784 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 10.833333 | 22.562500 | -11.729167 | 0.000000 | -8.972222 | 19.998774 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.377946 |
| branches | 8 | 123.822917 | 323.854167 | -200.031250 | -224.958334 | -196.888889 | 348.239139 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.439041 |
| cpu_cycles | 8 | 12045.135417 | 17287.916667 | -5242.781250 | -11803.458334 | -7951.361111 | 33292.104958 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 948.187500 | 3674.989583 | -2726.802083 | -1813.000000 | -2156.902778 | 4366.415929 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.543311 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
