# Summary: if25_rdcycle_r4_20260316__train_ret__victim_nonbranch

## Meta

- g_sink: `93221656`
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
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-8244`
- warmup: `8`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_nonbranch | 4 | 1117235.098958 | 1118285.093750 | -1049.994792 | -607.343750 | -1049.994792 | 4208.699631 | 1 | 3 | -3051.250000 | -1203.500000 | 1/3 | 1.000938 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 0.000000 | 34.687500 | -34.687500 | -43.500000 | -34.687500 | 20.338914 | 0 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 0.000000 | 363.250000 | -363.250000 | -392.000000 | -363.250000 | 250.862886 | 0 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 0.000000 | 25825.416667 | -25825.416667 | -22560.208333 | -25825.416667 | 16244.138345 | 0 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 0.000000 | 3059.354167 | -3059.354167 | -3099.500000 | -3059.354167 | 2253.349322 | 0 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
