# Summary: if25_rdcycle_r4_20260316__train_nonbranch__victim_direct

## Meta

- g_sink: `187424816`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With non-branch training, probe victim fall-through after the source instruction`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a non-branch at line offset 60; prediction hypothesis is straight-line fetch`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `4`
- warmup: `8`

## Address Layout

- probe_target: `0x1d040`
- train_source: `0x1303c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_direct | 4 | 1124821.151042 | 1124832.989583 | -11.838542 | 51.041667 | -11.838542 | 1125.191348 | 2 | 2 | -1278.750000 | -1326.000000 | 0/4 | 0.999985 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 12.125000 | 11.354167 | 0.770833 | 0.000000 | 0.770833 | 33.213502 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 171.145833 | 297.166667 | -126.020833 | 0.000000 | -126.020833 | 674.176865 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 13653.437500 | 18145.312500 | -4491.875000 | -1817.875000 | -4491.875000 | 32199.363129 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 3210.729167 | 4473.125000 | -1262.395833 | -428.208334 | -1262.395833 | 7817.453671 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
