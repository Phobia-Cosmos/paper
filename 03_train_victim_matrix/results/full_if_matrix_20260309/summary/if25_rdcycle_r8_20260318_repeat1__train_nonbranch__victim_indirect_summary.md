# Summary: if25_rdcycle_r8_20260318_repeat1__train_nonbranch__victim_indirect

## Meta

- g_sink: `332727344`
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
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `4`
- warmup: `12`

## Address Layout

- probe_target: `0x1f040`
- train_source: `0x1303c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_indirect | 8 | 1149504.650391 | 1149058.355469 | 446.294922 | 404.078125 | 366.468750 | 1024.025828 | 5 | 3 | 1882.625000 | 1917.500000 | 7/1 | 0.999600 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 10.979167 | 18.729167 | -7.750000 | -23.000000 | -14.513889 | 33.552586 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 308.760417 | 247.968750 | 60.791667 | 20.375000 | 9.180555 | 419.287131 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.168481 |
| cpu_cycles | 8 | 21513.104167 | 14785.052083 | 6728.052083 | 10090.666666 | 6640.180556 | 30613.267079 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.062776 |
| instructions | 8 | 4430.375000 | 1997.197917 | 2433.177083 | 2385.708334 | 2535.680556 | 4709.723350 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.088802 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
