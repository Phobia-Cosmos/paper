# Summary: pc_relative_mirror_rdcycle_r16_20260315__train_conditional__victim_indirect

## Meta

- g_sink: `220225072`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `Probe mirrored C' at victim-relative displacement matching training C; A->C=4036 bytes, B->C'=4036 bytes`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is taken `beq zero, zero, C`; probe mirrored C' at the same PC-relative displacement from B`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim entry prepares `t0`; source B is the final `jalr x0, t0, 0`; probe the mirrored C'`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `12`
- victim_to_probe_bytes: `4036`
- warmup: `8`

## Address Layout

- probe_target: `0x1b000`
- train_source: `0x1403c`
- victim_arch_target: `0x1a048`
- victim_entry_exec: `0x1a000`
- victim_source: `0x1a03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_indirect | 16 | 1153666.143229 | 1153621.582031 | 44.561198 | 615.229167 | 342.233333 | 1975.196483 | 10 | 6 | -189.187500 | 250.500000 | 9/7 | 0.999964 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 16 | 11.140625 | 9.989583 | 1.151042 | 0.000000 | 0.675000 | 20.867331 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.151473 |
| branches | 16 | 234.177083 | 112.739583 | 121.437500 | 0.000000 | 73.616667 | 271.630621 | 7 | 1 | 0.000000 | 0.000000 | 0/0 | 0.113225 |
| cpu_cycles | 16 | 9983.677083 | 13048.239583 | -3064.562500 | 0.000000 | -1272.308333 | 24936.041574 | 5 | 4 | 0.000000 | 0.000000 | 0/0 | 0.122000 |
| instructions | 16 | 2100.739583 | 1698.208333 | 402.531250 | 0.000000 | 489.416667 | 3537.512183 | 6 | 2 | 0.000000 | 0.000000 | 0/0 | 0.156661 |
| l1i_read_access | 16 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 16 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
