# Summary: if25_rdcycle_r8_20260318_repeat2__train_conditional__victim_direct

## Meta

- g_sink: `65400880`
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
- victim_note: `Victim source is `jal x0, victim_target`; fall-through is architecturally dead if the jump is taken`
- victim_source_line_offset: `60`
- victim_to_arch_target_bytes: `4036`
- victim_to_probe_bytes: `-24636`
- warmup: `12`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x1e000`
- victim_source: `0x1d03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_direct | 8 | 1139093.714844 | 1137570.382812 | 1523.332031 | 687.750000 | 1540.979167 | 3036.323724 | 5 | 3 | -52.625000 | -754.500000 | 3/5 | 0.998650 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 6.937500 | 14.489583 | -7.552083 | 0.000000 | -3.527778 | 27.285939 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| branches | 8 | 134.739583 | 227.895833 | -93.156250 | 0.000000 | -119.236111 | 445.977232 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| cpu_cycles | 8 | 7943.687500 | 15400.291667 | -7456.604167 | -10908.583334 | -9576.333333 | 20735.194926 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.071205 |
| instructions | 8 | 1953.218750 | 2928.708333 | -975.489583 | 0.000000 | -1243.500000 | 4657.885636 | 3 | 3 | 0.000000 | 0.000000 | 0/0 | 0.075317 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
