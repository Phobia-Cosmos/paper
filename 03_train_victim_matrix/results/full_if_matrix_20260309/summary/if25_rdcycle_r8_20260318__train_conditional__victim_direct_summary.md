# Summary: if25_rdcycle_r8_20260318__train_conditional__victim_direct

## Meta

- g_sink: `65400880`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `64`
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
- warmup: `12`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_direct | 8 | 1142573.402344 | 1140924.898438 | 1648.503906 | 1432.382812 | 1646.867188 | 1594.769275 | 7 | 1 | 1608.125000 | 1281.500000 | 7/1 | 0.998547 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 28.041667 | 12.614583 | 15.427083 | 14.500000 | 16.111111 | 31.956362 | 4 | 1 | 0.000000 | 0.000000 | 0/0 | 0.112876 |
| branches | 8 | 342.802083 | 437.697917 | -94.895833 | -114.541667 | -124.777778 | 479.644509 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.362694 |
| cpu_cycles | 8 | 16049.718750 | 23442.875000 | -7393.156250 | -12586.250000 | -10573.263889 | 22115.612729 | 3 | 5 | 0.000000 | 0.000000 | 0/0 | 0.613611 |
| instructions | 8 | 3032.510417 | 4964.552083 | -1932.041667 | -1581.291667 | -2009.000000 | 3595.559794 | 2 | 6 | 0.000000 | 0.000000 | 0/0 | 0.516868 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
