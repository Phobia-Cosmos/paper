# Summary: if25_rdcycle_r8_20260318__train_nonbranch__victim_indirect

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
| train_nonbranch__victim_indirect | 8 | 1157508.683594 | 1156132.693359 | 1375.990234 | 986.531250 | 870.679688 | 2300.247717 | 6 | 2 | 1846.375000 | 1327.500000 | 5/3 | 0.998844 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 11.062500 | 6.083333 | 4.979167 | 0.000000 | 4.291667 | 22.142129 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 189.500000 | 69.645833 | 119.854167 | 59.875000 | 132.680555 | 226.861071 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.051489 |
| cpu_cycles | 8 | 13024.750000 | 12722.062500 | 302.687500 | -346.541667 | -1564.972222 | 26335.118012 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.027384 |
| instructions | 8 | 1557.947917 | 2231.593750 | -673.645833 | 0.000000 | -513.486111 | 4098.268719 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.037883 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
