# Summary: if25_rdcycle_r8_20260318_repeat2__train_conditional__victim_conditional

## Meta

- g_sink: `63808560`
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
- victim_note: `Victim source is always-taken `beq zero, zero, victim_target`; fall-through is architecturally dead`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-41020`
- warmup: `12`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x22000`
- victim_source: `0x2103c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_conditional | 8 | 1139785.480469 | 1139599.269531 | 186.210938 | 436.492188 | 119.052083 | 1146.597511 | 5 | 3 | -3.250000 | 276.000000 | 6/2 | 0.999842 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 11.083333 | 12.625000 | -1.541667 | 0.000000 | 1.319444 | 25.456662 | 3 | 2 | 0.000000 | 0.000000 | 0/0 | 0.369240 |
| branches | 8 | 108.708333 | 235.322917 | -126.614583 | 0.000000 | -103.861111 | 360.533228 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.508487 |
| cpu_cycles | 8 | 1969.281250 | 29614.958333 | -27645.677083 | -28336.541667 | -29074.180556 | 20664.759617 | 1 | 6 | 0.000000 | 0.000000 | 0/0 | 0.890487 |
| instructions | 8 | 528.333333 | 3829.572917 | -3301.239583 | -4462.541666 | -3628.555555 | 3265.243276 | 1 | 5 | 0.000000 | 0.000000 | 0/0 | 0.401574 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
