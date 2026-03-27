# Summary: ex_smoke__train_indirect__victim_direct

## Meta

- attack_hit_rate: `0.000000`
- control_hit_rate: `0.000000`
- dcache_prepare: `dcache_civa`
- g_sink: `0`
- probe_code_bytes: `128`
- probe_note: `With indirect training, probe the training-semantics target C and observe whether shared line T becomes fast`
- reload_threshold: `68`
- samples: `24`
- scenario_reps: `64`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jalr x0, t0, 0`; screening probes the training indirect target C`
- train_reps: `512`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-16444`
- warmup: `4`

## Address Layout

- probe_line: `0x1981d040`
- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_direct | 2 | 5348.875000 | 5418.812500 | -69.937500 | -69.937500 | -69.937500 | 154.562500 | 1 | 1 | -246.000000 | -246.000000 | 0/1 | 1.012879 |
