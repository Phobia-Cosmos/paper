# Summary: ex25_rdcycle_r4_20260316__train_nonbranch__victim_indirect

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
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `4`
- warmup: `8`

## Address Layout

- probe_line: `0x8b0a040`
- probe_target: `0x1f040`
- train_source: `0x1303c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_nonbranch__victim_indirect | 4 | 22236.223958 | 21499.661458 | 736.562500 | 820.562500 | 736.562500 | 352.283363 | 4 | 0 | 399.750000 | 542.000000 | 3/1 | 0.967144 |
