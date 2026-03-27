# Summary: ex25_rdcycle_r4_20260316__train_conditional__victim_direct

## Meta

- attack_hit_rate: `0.000000`
- control_hit_rate: `0.000000`
- dcache_prepare: `dcache_civa`
- g_sink: `0`
- probe_code_bytes: `128`
- probe_note: `With conditional training, probe the training-semantics target C and observe whether shared line T becomes fast`
- reload_threshold: `65`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; screening probes the training conditional target C`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-24636`
- warmup: `8`

## Address Layout

- probe_line: `0x15ec9040`
- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_direct | 4 | 22365.302083 | 21868.078125 | 497.223958 | 500.197917 | 497.223958 | 130.870849 | 4 | 0 | 515.250000 | 514.000000 | 4/0 | 0.977779 |
