# Summary: full_if_matrix_rdcycle_r8_20260315__train_nonbranch__victim_direct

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
| train_nonbranch__victim_direct | 8 | 1125716.328125 | 1125615.429688 | 100.898438 | -517.364583 | -172.732639 | 1900.418178 | 3 | 5 | 490.500000 | 34.500000 | 4/4 | 0.999903 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 8.552083 | 20.343750 | -11.791667 | 0.000000 | -17.041667 | 39.517577 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 98.760417 | 291.187500 | -192.427083 | 0.000000 | -207.458333 | 535.114238 | 1 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 2991.197917 | 27436.833333 | -24445.635417 | -26486.375000 | -27641.013889 | 24001.976896 | 1 | 6 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 784.770833 | 3408.864583 | -2624.093750 | -2265.625000 | -2886.250000 | 4818.564437 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
