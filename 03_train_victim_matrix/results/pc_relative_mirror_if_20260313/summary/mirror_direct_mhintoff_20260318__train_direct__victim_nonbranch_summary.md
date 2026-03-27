# Summary: mirror_direct_mhintoff_20260318__train_direct__victim_nonbranch

## Meta

- g_sink: `213019744`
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
- victim_note: `Victim source B is a non-branch; the next instruction escapes before C' so the mirror target stays architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `16`
- victim_to_probe_bytes: `4036`
- warmup: `12`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1203c`
- victim_arch_target: `0x1604c`
- victim_source: `0x1603c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_nonbranch | 8 | 1138535.773438 | 1137377.572266 | 1158.201172 | 751.593750 | 957.815104 | 1715.520962 | 6 | 2 | 1096.125000 | 1063.000000 | 5/3 | 0.998988 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 17.718750 | 18.177083 | -0.458333 | 0.000000 | -4.791667 | 43.912140 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 157.572917 | 274.312500 | -116.739583 | -71.791667 | -155.263889 | 354.577256 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.159499 |
| cpu_cycles | 8 | 17811.145833 | 21071.531250 | -3260.385417 | -3772.500000 | -4062.527778 | 15383.220543 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.722343 |
| instructions | 8 | 2122.989583 | 4059.750000 | -1936.760417 | -3370.333334 | -2676.222222 | 3980.615946 | 2 | 6 | 0.000000 | 0.000000 | 0/0 | 0.395088 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
