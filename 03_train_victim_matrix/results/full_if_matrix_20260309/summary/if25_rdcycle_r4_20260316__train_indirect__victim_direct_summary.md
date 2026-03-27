# Summary: if25_rdcycle_r4_20260316__train_indirect__victim_direct

## Meta

- g_sink: `80896048`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With indirect training, probe the training indirect target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jalr x0, t0, 0`; probe the training indirect target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-16444`
- warmup: `8`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_direct | 4 | 1154805.942708 | 1154131.713542 | 674.229167 | 60.729167 | 674.229167 | 1650.224223 | 2 | 2 | 794.500000 | 424.000000 | 2/2 | 0.999444 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 7.250000 | 13.750000 | -6.500000 | 0.000000 | -6.500000 | 11.258330 | 0 | 1 | 0.000000 | 0.000000 | 0/0 | 0.474138 |
| branches | 4 | 331.625000 | 172.062500 | 159.562500 | 0.000000 | 159.562500 | 312.328994 | 1 | 1 | 0.000000 | 0.000000 | 0/0 | 0.274130 |
| cpu_cycles | 4 | 19293.375000 | 13748.500000 | 5544.875000 | 10923.666667 | 5544.875000 | 24482.089950 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.321637 |
| instructions | 4 | 4837.895833 | 1531.895833 | 3306.000000 | 3452.541666 | 3306.000000 | 3609.463076 | 2 | 1 | 0.000000 | 0.000000 | 0/0 | 0.276869 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
