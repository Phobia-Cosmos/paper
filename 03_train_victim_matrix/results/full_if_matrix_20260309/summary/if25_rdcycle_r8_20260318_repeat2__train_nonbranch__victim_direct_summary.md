# Summary: if25_rdcycle_r8_20260318_repeat2__train_nonbranch__victim_direct

## Meta

- g_sink: `254292016`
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
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `4`
- warmup: `12`

## Address Layout

- probe_target: `0x1d040`
- train_source: `0x1303c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_direct | 8 | 1159748.791016 | 1158318.355469 | 1430.435547 | 1757.687500 | 1629.552083 | 1398.422821 | 7 | 1 | 2993.375000 | 2749.000000 | 7/1 | 0.998740 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 15.479167 | 10.208333 | 5.270833 | 10.750000 | 6.888889 | 28.088271 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 253.604167 | 96.927083 | 156.677083 | 205.375000 | 175.277778 | 293.240638 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.041607 |
| cpu_cycles | 8 | 8595.968750 | 18009.906250 | -9413.937500 | -15577.041667 | -11641.652778 | 21330.573002 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.646787 |
| instructions | 8 | 2078.125000 | 4116.781250 | -2038.656250 | -1486.875000 | -2099.694444 | 5254.357421 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.246496 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
