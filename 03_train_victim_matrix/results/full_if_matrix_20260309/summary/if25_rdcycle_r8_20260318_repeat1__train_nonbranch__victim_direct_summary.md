# Summary: if25_rdcycle_r8_20260318_repeat1__train_nonbranch__victim_direct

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
| train_nonbranch__victim_direct | 8 | 1141489.908203 | 1141598.103516 | -108.195312 | 904.984375 | 384.453125 | 3634.216275 | 6 | 2 | 1885.375000 | 1719.000000 | 7/1 | 1.000093 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 8.614583 | 19.239583 | -10.625000 | -12.041666 | -11.861111 | 28.798269 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.676339 |
| branches | 8 | 88.552083 | 308.406250 | -219.854167 | -141.208334 | -235.152778 | 448.370034 | 2 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 9201.375000 | 20920.895833 | -11719.520833 | -24692.291667 | -15754.194444 | 21381.807420 | 2 | 6 | 0.000000 | 0.000000 | 0/0 | 0.262408 |
| instructions | 8 | 1536.270833 | 4419.770833 | -2883.500000 | -4045.250000 | -3319.986111 | 3941.794520 | 1 | 5 | 0.000000 | 0.000000 | 0/0 | 0.922128 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
