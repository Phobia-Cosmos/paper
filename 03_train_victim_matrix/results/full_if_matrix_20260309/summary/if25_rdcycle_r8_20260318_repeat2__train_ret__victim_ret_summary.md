# Summary: if25_rdcycle_r8_20260318_repeat2__train_ret__victim_ret

## Meta

- g_sink: `159363888`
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
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-36916`
- warmup: `12`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_ret | 8 | 1134505.107422 | 1134190.505859 | 314.601562 | 340.375000 | 364.291667 | 1074.581539 | 5 | 3 | 911.250000 | 957.500000 | 6/2 | 0.999730 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 25.906250 | 17.437500 | 8.468750 | 18.833334 | 8.916667 | 28.210701 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.541140 |
| branches | 8 | 309.489583 | 355.625000 | -46.135417 | 104.583333 | -31.680556 | 406.319624 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.499680 |
| cpu_cycles | 8 | 16551.010417 | 19520.239583 | -2969.229167 | 5859.791667 | -950.388889 | 23651.820401 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 1.482535 |
| instructions | 8 | 4221.500000 | 3174.239583 | 1047.260417 | 2133.250000 | 1461.291667 | 4107.930153 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.560775 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
