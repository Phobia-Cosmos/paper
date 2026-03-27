# Summary: if25_rdcycle_r8_20260318_repeat2__train_indirect__victim_indirect

## Meta

- g_sink: `146691120`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With indirect training, probe the training indirect target rather than the victim's architectural path`
- samples: `64`
- scenario_reps: `256`
- timer_backend: `rdcycle`
- timer_request: `rdcycle`
- train_note: `Training source is `jalr x0, t0, 0`; probe the training indirect target`
- train_reps: `2048`
- train_source_line_offset: `60`
- train_victim_low12_match: `yes`
- victim_note: `Victim source of interest is the final `jalr x0, t0, 0`; entry code only prepares `t0``
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-24636`
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_indirect | 8 | 1141099.195312 | 1139978.984375 | 1120.210938 | 703.867188 | 732.643229 | 2204.365280 | 6 | 2 | 398.875000 | 84.500000 | 4/4 | 0.999055 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 3.614583 | 23.208333 | -19.593750 | -20.083333 | -17.583333 | 18.129379 | 0 | 5 | 0.000000 | 0.000000 | 0/0 | 0.195605 |
| branches | 8 | 315.062500 | 477.593750 | -162.531250 | -3.875000 | -126.930556 | 512.508662 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.363688 |
| cpu_cycles | 8 | 18909.531250 | 27048.531250 | -8139.000000 | -84.416666 | -6771.180555 | 12372.281572 | 4 | 4 | 0.000000 | 0.000000 | 0/0 | 0.816641 |
| instructions | 8 | 3842.677083 | 5056.239583 | -1213.562500 | 0.000000 | -720.194445 | 2378.685311 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.692807 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
