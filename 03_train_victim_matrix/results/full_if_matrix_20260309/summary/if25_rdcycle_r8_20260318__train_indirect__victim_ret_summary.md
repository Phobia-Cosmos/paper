# Summary: if25_rdcycle_r8_20260318__train_indirect__victim_ret

## Meta

- g_sink: `129909808`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With indirect training, probe the training indirect target rather than the victim's architectural path`
- samples: `64`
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
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_ret | 8 | 1134569.271484 | 1132779.535156 | 1789.736328 | 2528.031250 | 2147.757812 | 1721.295287 | 7 | 1 | 2230.125000 | 2411.000000 | 6/2 | 0.998425 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 32.000000 | 2.750000 | 29.250000 | 27.791667 | 25.875000 | 26.768750 | 6 | 0 | 0.000000 | 0.000000 | 0/0 | 0.102167 |
| branches | 8 | 463.125000 | 279.208333 | 183.916667 | 418.666667 | 243.125000 | 483.883988 | 5 | 3 | 0.000000 | 0.000000 | 0/0 | 0.637785 |
| cpu_cycles | 8 | 19244.489583 | 14035.572917 | 5208.916667 | 5786.500000 | 6375.180556 | 18295.998872 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.410053 |
| instructions | 8 | 4782.500000 | 2695.208333 | 2087.291667 | 3381.750000 | 2465.555555 | 3775.941398 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.734870 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
