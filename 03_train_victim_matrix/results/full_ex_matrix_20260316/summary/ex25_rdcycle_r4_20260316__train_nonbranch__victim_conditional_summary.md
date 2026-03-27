# Summary: ex25_rdcycle_r4_20260316__train_nonbranch__victim_conditional

## Meta

- attack_hit_rate: `0.000000`
- control_hit_rate: `0.000000`
- dcache_prepare: `dcache_civa`
- g_sink: `0`
- probe_code_bytes: `128`
- probe_note: `With non-branch training, probe victim fall-through C and observe whether shared line T becomes fast`
- reload_threshold: `65`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a non-branch at line offset 60; prediction hypothesis is straight-line frontend flow`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `8`
- warmup: `8`

## Address Layout

- probe_line: `0x2fea8040`
- probe_target: `0x21044`
- train_source: `0x1303c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_conditional | 4 | 22051.125000 | 21662.234375 | 388.890625 | 424.197917 | 388.890625 | 164.304269 | 4 | 0 | 642.000000 | 512.000000 | 4/0 | 0.982333 |
