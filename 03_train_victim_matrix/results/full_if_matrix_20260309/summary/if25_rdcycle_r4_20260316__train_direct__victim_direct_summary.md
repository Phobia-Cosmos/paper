# Summary: if25_rdcycle_r4_20260316__train_direct__victim_direct

## Meta

- g_sink: `17145904`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With direct training, probe the training direct target rather than the victim's architectural path`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; probe the training direct target as the predicted frontend destination`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-32828`
- warmup: `8`

## Address Layout

- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_direct | 4 | 1112951.005208 | 1113111.677083 | -160.671875 | -1051.354167 | -160.671875 | 2913.795881 | 1 | 3 | 63.250000 | -1754.000000 | 1/3 | 1.000152 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 0.000000 | 55.166667 | -55.166667 | -53.416667 | -55.166666 | 6.735839 | 0 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 4 | 0.000000 | 810.583333 | -810.583333 | -757.083333 | -810.583333 | 246.889511 | 0 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 4 | 0.000000 | 31371.687500 | -31371.687500 | -31579.291667 | -31371.687500 | 9428.410197 | 0 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 0.000000 | 7244.854167 | -7244.854167 | -6813.000000 | -7244.854167 | 2419.655445 | 0 | 4 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
