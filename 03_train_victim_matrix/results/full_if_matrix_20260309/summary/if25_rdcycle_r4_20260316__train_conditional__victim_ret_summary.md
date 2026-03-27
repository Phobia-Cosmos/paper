# Summary: if25_rdcycle_r4_20260316__train_conditional__victim_ret

## Meta

- g_sink: `76125232`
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
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-49212`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_ret | 4 | 1169739.723958 | 1172862.708333 | -3122.984375 | -3009.895833 | -3122.984375 | 947.270384 | 0 | 4 | -2429.250000 | -2290.000000 | 0/4 | 1.002674 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 11.458333 | 0.000000 | 11.458333 | 0.000000 | 11.458333 | 19.846415 | 1 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 170.750000 | 0.000000 | 170.750000 | 0.000000 | 170.750000 | 295.747675 | 1 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 19710.729167 | 13318.562500 | 6392.166667 | 24996.666667 | 6392.166666 | 34484.344360 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 3242.312500 | 1716.187500 | 1526.125000 | 3037.166666 | 1526.125000 | 5528.244834 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
