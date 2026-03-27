# Summary: if25_rdcycle_r4_20260316__train_conditional__victim_conditional

## Meta

- g_sink: `51467312`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; probe the training conditional target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-41020`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_conditional | 4 | 1127008.921875 | 1128343.984375 | -1335.062500 | -613.156250 | -1335.062500 | 1956.883657 | 1 | 3 | 956.250000 | 1094.000000 | 3/1 | 1.001206 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 8.687500 | 28.354167 | -19.666667 | -7.625000 | -19.666667 | 26.015020 | 0 | 2 | 0.000000 | 0.000000 | 0/0 | 0.359712 |
| branches | 4 | 341.083333 | 417.437500 | -76.354167 | 0.000000 | -76.354167 | 237.609408 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.610735 |
| cpu_cycles | 4 | 25265.062500 | 34654.416667 | -9389.354167 | -6184.125000 | -9389.354167 | 29194.601130 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.710376 |
| instructions | 4 | 3195.291667 | 8673.604166 | -5478.312500 | -5060.291666 | -5478.312500 | 5599.163385 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.543397 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
