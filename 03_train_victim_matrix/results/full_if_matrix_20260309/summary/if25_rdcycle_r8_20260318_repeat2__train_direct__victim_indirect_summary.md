# Summary: if25_rdcycle_r8_20260318_repeat2__train_direct__victim_indirect

## Meta

- g_sink: `45060144`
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
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-41020`
- warmup: `12`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_indirect | 8 | 1132287.537109 | 1129880.417969 | 2407.119141 | 1204.164062 | 1414.898438 | 4006.809757 | 6 | 2 | 3629.000000 | 2565.500000 | 5/3 | 0.997894 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 9.770833 | 16.895833 | -7.125000 | 0.000000 | -6.055555 | 23.700204 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.072512 |
| branches | 8 | 350.114583 | 331.625000 | 18.489583 | 0.000000 | -2.305556 | 114.419022 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.522271 |
| cpu_cycles | 8 | 17299.677083 | 18194.781250 | -895.104167 | 0.000000 | 1021.847222 | 7728.312088 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.980960 |
| instructions | 8 | 3302.416667 | 3841.197917 | -538.781250 | 0.000000 | -51.388889 | 1678.802466 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.896230 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
