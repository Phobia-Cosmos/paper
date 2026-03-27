# Summary: if25_rdcycle_r8_20260318_repeat2__train_ret__victim_indirect

## Meta

- g_sink: `159627312`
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
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-20532`
- warmup: `12`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_indirect | 8 | 1141478.001953 | 1140262.876953 | 1215.125000 | 1669.632812 | 1145.604167 | 2640.421353 | 5 | 3 | 2140.875000 | 1895.000000 | 6/2 | 0.998943 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 24.197917 | 18.364583 | 5.833333 | 3.166666 | 7.013889 | 29.606564 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.197471 |
| branches | 8 | 320.291667 | 362.791667 | -42.500000 | -1.416667 | -9.708333 | 544.370186 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.377553 |
| cpu_cycles | 8 | 15544.093750 | 19017.322917 | -3473.229167 | -1006.708334 | -3324.500000 | 23314.648852 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.917040 |
| instructions | 8 | 2812.427083 | 4042.750000 | -1230.322917 | -1071.333333 | -1284.694445 | 5516.009158 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.792428 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
