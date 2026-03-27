# Summary: mirror_direct_mhintoff_20260318__train_direct__victim_ret

## Meta

- g_sink: `545644592`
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
- victim_note: `Victim source B is `ret`; mirrored C' is never architecturally reached if the return executes normally`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4036`
- warmup: `12`

## Address Layout

- probe_target: `0x1f000`
- train_source: `0x1203c`
- victim_source: `0x1e03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_ret | 8 | 1170982.503906 | 1170811.841797 | 170.662109 | -193.296875 | 240.106771 | 2256.905097 | 4 | 4 | 1246.750000 | 699.000000 | 6/2 | 0.999821 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 20.729167 | 8.531250 | 12.197917 | 15.250000 | 17.527778 | 30.443194 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.041078 |
| branches | 8 | 302.739583 | 188.375000 | 114.364583 | 245.041666 | 157.680555 | 519.631193 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.027361 |
| cpu_cycles | 8 | 11198.270833 | 13900.208333 | -2701.937500 | -3745.583334 | -2987.402778 | 21593.867383 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.166606 |
| instructions | 8 | 2643.427084 | 2476.989583 | 166.437500 | 0.000000 | 419.694445 | 4523.792895 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.147454 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
