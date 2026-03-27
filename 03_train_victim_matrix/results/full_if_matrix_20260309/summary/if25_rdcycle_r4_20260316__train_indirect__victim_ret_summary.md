# Summary: if25_rdcycle_r4_20260316__train_indirect__victim_ret

## Meta

- g_sink: `85062704`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With indirect training, probe the training indirect target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jalr x0, t0, 0`; probe the training indirect target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-41020`
- warmup: `8`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_ret | 4 | 1162614.817708 | 1163217.843750 | -603.026041 | 266.375000 | -603.026041 | 3221.206207 | 2 | 2 | 812.250000 | 1173.000000 | 3/1 | 1.000463 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 16.333333 | 14.312500 | 2.020833 | 0.000000 | 2.020833 | 18.349082 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.605922 |
| branches | 4 | 334.833333 | 248.625000 | 86.208333 | 117.250000 | 86.208333 | 432.479196 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.951973 |
| cpu_cycles | 4 | 24021.104167 | 21515.312500 | 2505.791667 | 286.916667 | 2505.791666 | 7645.166782 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.798254 |
| instructions | 4 | 4677.604167 | 3902.770834 | 774.833333 | 1069.791667 | 774.833333 | 4357.400236 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 1.480566 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
