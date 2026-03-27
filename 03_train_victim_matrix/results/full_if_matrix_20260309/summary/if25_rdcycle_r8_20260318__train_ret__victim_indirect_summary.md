# Summary: if25_rdcycle_r8_20260318__train_ret__victim_indirect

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
| train_ret__victim_indirect | 8 | 1148705.380859 | 1147683.578125 | 1021.802734 | 1034.289062 | 985.348958 | 2290.132012 | 5 | 3 | 1701.125000 | 1165.500000 | 6/2 | 0.999088 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 15.437500 | 13.635417 | 1.802083 | 0.000000 | 0.277778 | 31.261274 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.243590 |
| branches | 8 | 302.197917 | 246.489583 | 55.708333 | 70.625000 | 12.833333 | 495.009054 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.269192 |
| cpu_cycles | 8 | 13249.364583 | 21932.354167 | -8682.989583 | 0.000000 | -6595.097222 | 20475.825422 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 1.112935 |
| instructions | 8 | 2592.604167 | 2955.177083 | -362.572917 | 784.875000 | 169.333333 | 3228.742791 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.363876 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
