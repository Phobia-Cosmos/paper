# Summary: direct_candidates_mhintoff_20260317__train_direct__victim_indirect

## Meta

- g_sink: `45060144`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-41020`
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_indirect | 6 | 1123579.247396 | 1120248.458333 | 3330.789062 | 4081.601562 | 3961.949219 | 2808.573802 | 5 | 1 | 3275.000000 | 2069.000000 | 6/0 | 0.997035 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 6 | 27.347222 | 15.180556 | 12.166667 | 18.916666 | 16.416666 | 23.914150 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.183476 |
| branches | 6 | 391.930556 | 357.027778 | 34.902778 | -17.875000 | 41.416667 | 364.741777 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.496333 |
| cpu_cycles | 6 | 32118.930555 | 21664.111111 | 10454.819444 | 28193.250000 | 13745.354167 | 38825.392382 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.837050 |
| instructions | 6 | 6836.430556 | 4333.680556 | 2502.750000 | 3254.125000 | 3245.333333 | 8107.312540 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.852830 |
| l1i_read_access | 6 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 6 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
