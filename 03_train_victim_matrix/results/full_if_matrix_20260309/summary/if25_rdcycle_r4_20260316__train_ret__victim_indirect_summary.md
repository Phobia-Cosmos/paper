# Summary: if25_rdcycle_r4_20260316__train_ret__victim_indirect

## Meta

- g_sink: `117336112`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `272`
- probe_note: `With ret training, probe the training return-site continuation from the call/return pair`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a `ret`; probe the training return-site continuation`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-20532`
- warmup: `8`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_indirect | 4 | 1188742.385417 | 1191925.796875 | -3183.411459 | -2915.645834 | -3183.411459 | 2351.625867 | 0 | 4 | -3055.000000 | -3419.500000 | 1/3 | 1.002788 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 12.958333 | 9.625000 | 3.333333 | -7.708334 | 3.333333 | 29.209433 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 156.020833 | 55.125000 | 100.895833 | 0.000000 | 100.895833 | 315.190569 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 12503.770834 | 0.000000 | 12503.770834 | 10842.333334 | 12503.770834 | 12722.618999 | 2 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 3051.083333 | 366.125000 | 2684.958333 | 2645.416666 | 2684.958333 | 2685.540604 | 2 | 0 | 0.000000 | 0.000000 | 0/0 | 0.052958 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
