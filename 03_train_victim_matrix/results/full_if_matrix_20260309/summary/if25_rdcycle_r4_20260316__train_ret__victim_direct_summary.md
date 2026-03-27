# Summary: if25_rdcycle_r4_20260316__train_ret__victim_direct

## Meta

- g_sink: `117469232`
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
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-12340`
- warmup: `8`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_direct | 4 | 1132882.994792 | 1133129.453125 | -246.458333 | 254.947917 | -246.458333 | 2363.949979 | 3 | 1 | 501.250000 | -96.000000 | 2/2 | 1.000164 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 11.625000 | 8.416667 | 3.208333 | 8.000000 | 3.208333 | 23.866927 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 289.895833 | 454.354167 | -164.458333 | -478.500000 | -164.458333 | 651.878207 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.850577 |
| cpu_cycles | 4 | 16676.812500 | 18081.229167 | -1404.416667 | -7499.916667 | -1404.416667 | 28535.145423 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.132572 |
| instructions | 4 | 4441.208334 | 4315.687500 | 125.520834 | -1207.958333 | 125.520834 | 6592.927947 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 1.463156 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
