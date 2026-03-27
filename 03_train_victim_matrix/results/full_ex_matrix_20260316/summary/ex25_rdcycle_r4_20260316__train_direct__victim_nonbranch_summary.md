# Summary: ex25_rdcycle_r4_20260316__train_direct__victim_nonbranch

## Meta

- attack_hit_rate: `0.999023`
- control_hit_rate: `0.000000`
- dcache_prepare: `dcache_civa`
- g_sink: `0`
- probe_code_bytes: `128`
- probe_note: `With direct training, probe the training-semantics target C and observe whether shared line T becomes fast`
- reload_threshold: `65`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; screening probes the training direct target C`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-28732`
- warmup: `8`

## Address Layout

- probe_line: `0xb2a3040`
- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_nonbranch | 4 | 20817.968750 | 12891.640625 | 7926.328125 | 7981.020834 | 7926.328125 | 210.696004 | 4 | 0 | 7936.000000 | 7936.000000 | 4/0 | 0.619319 |
