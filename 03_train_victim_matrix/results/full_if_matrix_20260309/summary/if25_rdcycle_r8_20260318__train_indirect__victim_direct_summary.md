# Summary: if25_rdcycle_r8_20260318__train_indirect__victim_direct

## Meta

- g_sink: `150384688`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With indirect training, probe the training indirect target rather than the victim's architectural path`
- samples: `64`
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
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_direct | 8 | 1133599.728516 | 1132103.857422 | 1495.871094 | 1972.046875 | 1558.466146 | 1558.112754 | 6 | 2 | 1946.125000 | 2187.500000 | 7/1 | 0.998658 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 21.000000 | 17.989583 | 3.010417 | 4.541666 | 4.652778 | 21.064815 | 4 | 2 | 0.000000 | 0.000000 | 0/0 | 0.364254 |
| branches | 8 | 520.031250 | 389.697917 | 130.333333 | 63.625000 | 58.416667 | 588.930961 | 5 | 2 | 0.000000 | 0.000000 | 0/0 | 0.444991 |
| cpu_cycles | 8 | 26195.156250 | 27434.166667 | -1239.010417 | -10272.458334 | -4678.722222 | 30889.690648 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 1.281485 |
| instructions | 8 | 4716.385417 | 4312.864584 | 403.520833 | 259.291667 | -728.500000 | 5699.561787 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.670355 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
