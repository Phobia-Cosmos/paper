# Summary: if25_rdcycle_r8_20260318__train_conditional__victim_conditional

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
| train_conditional__victim_conditional | 8 | 1158037.279297 | 1156013.062500 | 2024.216797 | 1987.296875 | 2136.747396 | 2955.977247 | 6 | 2 | 2443.875000 | 1378.500000 | 5/3 | 0.998260 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 17.375000 | 17.677083 | -0.302083 | 9.833334 | 1.694444 | 31.121121 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.053832 |
| branches | 8 | 147.687500 | 198.302083 | -50.614583 | -47.208334 | -30.972222 | 273.496505 | 3 | 4 | 0.000000 | 0.000000 | 0/0 | 0.153201 |
| cpu_cycles | 8 | 9625.750000 | 26063.229167 | -16437.479167 | -28035.208333 | -18705.555555 | 26431.097845 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 1.266743 |
| instructions | 8 | 1097.052083 | 2467.166667 | -1370.114583 | -1538.791667 | -1300.291667 | 2289.196933 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.574078 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
