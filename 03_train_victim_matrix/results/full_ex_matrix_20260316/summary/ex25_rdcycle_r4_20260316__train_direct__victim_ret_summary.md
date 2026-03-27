# Summary: ex25_rdcycle_r4_20260316__train_direct__victim_ret

## Meta

- attack_hit_rate: `0.000000`
- control_hit_rate: `0.000000`
- dcache_prepare: `dcache_civa`
- g_sink: `0`
- probe_code_bytes: `128`
- probe_note: `With direct training, probe the training-semantics target C and observe whether shared line T becomes fast`
- reload_threshold: `68`
- samples: `48`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jal x0, target`; screening probes the training direct target C`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `ret`; architecturally it returns to the caller and should not execute its own fall-through`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-57404`
- warmup: `8`

## Address Layout

- probe_line: `0x2c62d040`
- probe_target: `0x15000`
- train_source: `0x1403c`
- victim_source: `0x2303c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_direct__victim_ret | 4 | 22047.208333 | 21676.776042 | 370.432292 | 415.072917 | 370.432292 | 151.982577 | 4 | 0 | 538.000000 | 514.000000 | 4/0 | 0.983238 |
