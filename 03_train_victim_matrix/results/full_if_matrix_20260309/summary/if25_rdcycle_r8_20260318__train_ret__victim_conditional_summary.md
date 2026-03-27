# Summary: if25_rdcycle_r8_20260318__train_ret__victim_conditional

## Meta

- g_sink: `126726448`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `272`
- probe_note: `With ret training, probe the training return-site continuation from the call/return pair`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a `ret`; probe the training return-site continuation`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-28724`
- warmup: `12`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_conditional | 8 | 1170363.132812 | 1167232.673828 | 3130.458984 | 3361.140625 | 3030.856771 | 1998.992494 | 8 | 0 | 3892.625000 | 3426.500000 | 8/0 | 0.997346 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 12.583333 | 22.427083 | -9.843750 | -19.708334 | -12.527778 | 22.923879 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.568545 |
| branches | 8 | 277.364583 | 330.218750 | -52.854167 | -83.958333 | -27.611111 | 354.318207 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.374391 |
| cpu_cycles | 8 | 12414.812500 | 14314.250000 | -1899.437500 | -5790.375000 | -2062.055555 | 17376.897544 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.917455 |
| instructions | 8 | 2404.947917 | 2839.770833 | -434.822917 | -831.333333 | -273.055556 | 3393.309383 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.386244 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
