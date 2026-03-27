# Summary: pc_relative_mirror_rdcycle_r8_20260315__train_conditional__victim_nonbranch

## Meta

- g_sink: `137874528`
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
- victim_note: `Victim source B is a non-branch; the next instruction escapes before C' so the mirror target stays architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `16`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1403c`
- victim_arch_target: `0x1604c`
- victim_source: `0x1603c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_nonbranch | 8 | 1144370.385417 | 1144378.236979 | -7.851562 | -5.229167 | -29.048611 | 1202.441836 | 4 | 4 | 161.000000 | 193.500000 | 5/3 | 0.999997 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 24.791667 | 7.177083 | 17.614583 | 17.333334 | 16.527778 | 17.093084 | 5 | 1 | 0.000000 | 0.000000 | 0/0 | 0.237762 |
| branches | 8 | 401.593750 | 236.020833 | 165.572917 | 210.625000 | 213.902778 | 296.706863 | 6 | 1 | 0.000000 | 0.000000 | 0/0 | 0.655104 |
| cpu_cycles | 8 | 17113.083333 | 18332.635416 | -1219.552083 | 7130.916667 | 431.625000 | 28951.213664 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.542710 |
| instructions | 8 | 3551.020833 | 3005.354167 | 545.666667 | 2088.041667 | 1200.277778 | 4142.779899 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.829639 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
