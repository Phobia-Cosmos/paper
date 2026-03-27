# Summary: ex25_rdcycle_r4_20260316__train_ret__victim_direct

## Meta

- attack_hit_rate: `0.000000`
- control_hit_rate: `0.000000`
- dcache_prepare: `dcache_civa`
- g_sink: `0`
- probe_code_bytes: `144`
- probe_note: `With ret training, probe the training-semantics target C and observe whether shared line T becomes fast`
- reload_threshold: `68`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is a `ret`; screening probes the training return-site continuation C`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-12340`
- warmup: `8`

## Address Layout

- probe_line: `0x3f64c040`
- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_direct | 4 | 22166.567708 | 21743.125000 | 423.442708 | 474.572917 | 423.442708 | 265.745644 | 4 | 0 | 596.750000 | 590.000000 | 4/0 | 0.980963 |
