# Summary: ex25_rdcycle_r4_20260316__train_ret__victim_ret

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
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-36916`
- warmup: `8`

## Address Layout

- probe_line: `0x204f040`
- probe_target: `0x1a008`
- train_source: `0x1b03c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_ret__victim_ret | 4 | 22249.140625 | 21823.776042 | 425.364583 | 380.968750 | 425.364583 | 127.918710 | 4 | 0 | 615.000000 | 600.000000 | 4/0 | 0.980874 |
