# Summary: if25_rdcycle_r8_20260318__train_ret__victim_nonbranch

## Meta

- g_sink: `131177240`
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
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-8244`
- warmup: `12`

## Address Layout

- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_nonbranch | 8 | 1148870.689453 | 1147294.236328 | 1576.453125 | 1163.109375 | 1670.151042 | 3626.138784 | 5 | 3 | 2572.250000 | 1391.500000 | 7/1 | 0.998613 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 27.395833 | 3.093750 | 24.302083 | 27.416666 | 23.805555 | 15.965563 | 6 | 0 | 0.000000 | 0.000000 | 0/0 | 0.067784 |
| branches | 8 | 398.812500 | 211.062500 | 187.750000 | 220.625000 | 173.986111 | 194.376058 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.319558 |
| cpu_cycles | 8 | 14354.500000 | 15168.104166 | -813.604166 | -1453.500000 | 238.763889 | 15543.705649 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.520290 |
| instructions | 8 | 3403.343750 | 2816.864583 | 586.479167 | 661.208333 | 490.916667 | 1878.979949 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.523358 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
