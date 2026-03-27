# Summary: if25_rdcycle_r8_20260318_repeat1__train_direct__victim_nonbranch

## Meta

- g_sink: `24074264`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-28732`
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_nonbranch | 8 | 1155351.449219 | 1153514.205078 | 1837.244141 | 2218.453125 | 1831.226562 | 1576.971301 | 6 | 2 | 1400.750000 | 1301.500000 | 6/2 | 0.998426 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 9.291667 | 11.114583 | -1.822917 | 0.000000 | 0.486111 | 31.286602 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 195.270833 | 240.187500 | -44.916667 | 0.000000 | -27.166667 | 546.006024 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 17766.052083 | 21873.666667 | -4107.614583 | -9976.916666 | -7217.222222 | 34596.835540 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.550970 |
| instructions | 8 | 2630.322917 | 2132.260417 | 498.062500 | 1061.625000 | 735.861111 | 5210.005072 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.038085 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
