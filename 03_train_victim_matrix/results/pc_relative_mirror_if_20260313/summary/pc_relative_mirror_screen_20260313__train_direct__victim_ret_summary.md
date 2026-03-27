# Summary: pc_relative_mirror_screen_20260313__train_direct__victim_ret

## Meta

- g_sink: `95349808`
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
- victim_note: `Victim source B is `ret`; mirrored C' is never architecturally reached if the return executes normally`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4036`
- warmup: `6`

## Address Layout

- probe_target: `0x1f000`
- train_source: `0x1203c`
- victim_source: `0x1e03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_ret | 3 | 1038.222222 | 1031.277778 | 6.944444 | 8.375000 | 6.944444 | 2.447205 | 3 | 0 | 8.000000 | 9.000000 | 3/0 | 0.993253 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 3 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 3 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 3 | 31.027778 | 31.000000 | 0.027778 | 0.000000 | 0.027778 | 0.039284 | 1 | 0 | 0.000000 | 0.000000 | 0/0 | 0.999106 |
| l1i_read_access | 3 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 3 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
