# Summary: if25_rdcycle_r8_20260318_repeat1__train_nonbranch__victim_ret

## Meta

- g_sink: `485995056`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With non-branch training, probe victim fall-through after the source instruction`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a non-branch at line offset 60; prediction hypothesis is straight-line fetch`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `4`
- warmup: `12`

## Address Layout

- probe_target: `0x23040`
- train_source: `0x1303c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_ret | 8 | 1153681.964844 | 1146139.351562 | 7542.613281 | 1791.382812 | 2480.557292 | 14387.053907 | 8 | 0 | 7346.625000 | 3727.500000 | 7/1 | 0.993638 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 17.979167 | 16.156250 | 1.822917 | 0.000000 | 4.055556 | 41.075884 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 135.229167 | 586.156250 | -450.927083 | -680.708333 | -487.194444 | 481.064979 | 2 | 6 | 0.000000 | 0.000000 | 0/0 | 0.171441 |
| cpu_cycles | 8 | 10784.479167 | 22784.312500 | -11999.833333 | -26819.833333 | -16085.722222 | 28162.478817 | 2 | 6 | 0.000000 | 0.000000 | 0/0 | 0.241382 |
| instructions | 8 | 1057.791667 | 5584.239583 | -4526.447917 | -6549.625000 | -4894.138889 | 4239.569746 | 2 | 6 | 0.000000 | 0.000000 | 0/0 | 0.206130 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
