# Summary: if25_rdcycle_r4_20260316__train_conditional__victim_direct

## Meta

- g_sink: `64069680`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; probe the training conditional target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-24636`
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_direct | 4 | 1135276.588542 | 1135930.072917 | -653.484375 | -591.479167 | -653.484375 | 1682.480165 | 2 | 2 | -411.250000 | 66.000000 | 3/1 | 1.000592 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 37.125000 | 16.833333 | 20.291667 | 39.750000 | 20.291667 | 39.884795 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.095373 |
| branches | 4 | 428.125000 | 220.062500 | 208.062500 | 481.291667 | 208.062500 | 493.179957 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.085743 |
| cpu_cycles | 4 | 29246.562500 | 6132.333333 | 23114.229167 | 22996.583333 | 23114.229167 | 16924.773847 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.253941 |
| instructions | 4 | 5324.312500 | 1841.145833 | 3483.166667 | 4348.125000 | 3483.166667 | 5974.010822 | 3 | 1 | 0.000000 | 0.000000 | 0/0 | 0.066520 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
