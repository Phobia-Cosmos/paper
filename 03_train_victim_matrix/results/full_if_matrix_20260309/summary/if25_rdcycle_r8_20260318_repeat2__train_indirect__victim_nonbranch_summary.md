# Summary: if25_rdcycle_r8_20260318_repeat2__train_indirect__victim_nonbranch

## Meta

- g_sink: `160764952`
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
- victim_note: `Victim source is a non-branch at line offset 60; its fall-through is also its architectural path`
- victim_source_line_offset: `60`
- victim_to_probe_bytes: `-12348`
- warmup: `12`

## Address Layout

- probe_target: `0x19000`
- train_source: `0x1803c`
- victim_source: `0x1c03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_indirect__victim_nonbranch | 8 | 1146691.101562 | 1145697.441406 | 993.660156 | 769.039062 | 980.661458 | 1455.561061 | 6 | 2 | 1223.250000 | 807.500000 | 6/2 | 0.999158 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 23.479167 | 16.927083 | 6.552083 | 0.000000 | -2.583333 | 47.523494 | 2 | 3 | 0.000000 | 0.000000 | 0/0 | 0.310089 |
| branches | 8 | 492.020833 | 346.552083 | 145.468750 | 334.041667 | 108.708333 | 804.733300 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.388433 |
| cpu_cycles | 8 | 26270.083333 | 22705.708333 | 3564.375000 | 2172.291666 | 2168.486111 | 26475.451372 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 1.052065 |
| instructions | 8 | 5533.979167 | 4791.437500 | 742.541667 | 0.125000 | 285.291667 | 7254.695429 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 0.775264 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
