# Summary: if25_rdcycle_r8_20260318_repeat2__train_conditional__victim_indirect

## Meta

- g_sink: `47555632`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is always-taken `beq zero, zero, target`; probe the training conditional target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-32828`
- warmup: `12`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_indirect | 8 | 1151792.785156 | 1149985.060547 | 1807.724609 | 1823.757812 | 1864.455729 | 2262.720309 | 6 | 2 | 3125.125000 | 3084.500000 | 8/0 | 0.998467 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 11.250000 | 13.031250 | -1.781250 | 0.000000 | -1.805555 | 16.931435 | 2 | 2 | 0.000000 | 0.000000 | 0/0 | 0.139853 |
| branches | 8 | 236.520833 | 169.031250 | 67.489583 | 0.000000 | 21.291667 | 322.958286 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.189203 |
| cpu_cycles | 8 | 16737.927083 | 17774.989583 | -1037.062500 | 637.708333 | -739.458333 | 18256.720437 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.416597 |
| instructions | 8 | 3888.729167 | 3901.291667 | -12.562500 | 30.250000 | 239.027778 | 5198.985189 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.350299 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
