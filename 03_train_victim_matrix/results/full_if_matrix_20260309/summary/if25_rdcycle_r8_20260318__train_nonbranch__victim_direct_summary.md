# Summary: if25_rdcycle_r8_20260318__train_nonbranch__victim_direct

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
| train_nonbranch__victim_direct | 8 | 1132172.175781 | 1131825.644531 | 346.531250 | 766.554688 | 631.130208 | 1776.165793 | 6 | 2 | 801.750000 | 1217.000000 | 6/2 | 0.999673 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 5.552083 | 19.093750 | -13.541667 | -13.250000 | -14.722222 | 23.429786 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.043387 |
| branches | 8 | 78.020833 | 283.041667 | -205.020833 | -113.000000 | -189.916667 | 417.189794 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.028288 |
| cpu_cycles | 8 | 3030.125000 | 15412.229167 | -12382.104167 | -16143.458334 | -14631.638889 | 18741.520166 | 1 | 5 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 8 | 692.510417 | 2288.552083 | -1596.041667 | -753.583333 | -1537.486111 | 4045.087696 | 1 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
