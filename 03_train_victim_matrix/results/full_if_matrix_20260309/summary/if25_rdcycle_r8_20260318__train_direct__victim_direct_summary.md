# Summary: if25_rdcycle_r8_20260318__train_direct__victim_direct

## Meta

- g_sink: `22540336`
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
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-32828`
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_direct | 8 | 1158951.158203 | 1157422.365234 | 1528.792969 | 785.640625 | 1314.218750 | 3283.145157 | 4 | 4 | 1101.125000 | 914.500000 | 5/3 | 0.998670 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 25.635417 | 19.645833 | 5.989583 | 9.375000 | 5.763889 | 34.640250 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.314641 |
| branches | 8 | 447.437500 | 485.697917 | -38.260417 | 3.541666 | -6.305555 | 371.061939 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.790654 |
| cpu_cycles | 8 | 15921.197917 | 25318.010417 | -9396.812500 | -2969.916666 | -6534.750000 | 23965.542949 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.423384 |
| instructions | 8 | 3906.031250 | 4471.854167 | -565.822917 | -62.458334 | -265.875000 | 3414.626609 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.904909 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
