# Summary: full_if_matrix_rdcycle_r8_20260315__train_indirect__victim_ret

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
| train_indirect__victim_ret | 8 | 1145558.200521 | 1143334.169271 | 2224.031250 | 2062.906250 | 2056.020833 | 3212.623409 | 6 | 2 | 2678.000000 | 2250.000000 | 5/3 | 0.998046 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 14.625000 | 27.864583 | -13.239583 | 0.000000 | -12.944444 | 30.794301 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.782192 |
| branches | 8 | 462.937500 | 378.625000 | 84.312500 | 40.500000 | 106.555556 | 516.859135 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.631135 |
| cpu_cycles | 8 | 23734.458333 | 23755.041667 | -20.583333 | -2065.958333 | -2285.111111 | 18841.455805 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.829233 |
| instructions | 8 | 6029.635417 | 4045.625000 | 1984.010417 | 1099.208333 | 2097.819444 | 4271.046180 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.937984 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
