# Summary: if25_rdcycle_r8_20260318__train_ret__victim_direct

## Meta

- g_sink: `159629360`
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
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-12340`
- warmup: `12`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_direct | 8 | 1149632.755859 | 1146660.429688 | 2972.326172 | 3915.546875 | 2965.598958 | 2957.297574 | 6 | 2 | 3958.750000 | 4167.500000 | 6/2 | 0.997372 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 16.125000 | 23.468750 | -7.343750 | -13.875000 | -10.805556 | 31.675860 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.365346 |
| branches | 8 | 374.489583 | 519.375000 | -144.885417 | 2.333334 | -114.361111 | 275.441848 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.628378 |
| cpu_cycles | 8 | 21205.375000 | 22084.385417 | -879.010417 | 3948.333333 | 2007.986111 | 12066.882995 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.809222 |
| instructions | 8 | 4286.583333 | 4686.322917 | -399.739583 | 23.000000 | -113.791667 | 1808.929923 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.740542 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
