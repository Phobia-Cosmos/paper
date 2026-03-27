# Summary: if25_rdcycle_r4_20260316__train_conditional__victim_indirect

## Meta

- g_sink: `43602992`
- icache_prepare: `iiall`
- perf_note: `clear_bit63_from_raw_perf_reads`
- perf_samples: `12`
- perf_scenario_reps: `64`
- probe_body_bytes: `256`
- probe_note: `With conditional training, probe the training conditional target rather than the victim's architectural path`
- samples: `48`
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
- warmup: `8`

## Address Layout

- probe_target: `0x17000`
- train_source: `0x1603c`
- victim_arch_target: `0x20000`
- victim_entry_exec: `0x1f000`
- victim_source: `0x1f03c`

## Cases

| case | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| train_conditional__victim_indirect | 4 | 1113126.416667 | 1115690.390625 | -2563.973958 | -3168.906250 | -2563.973958 | 2132.859945 | 1 | 3 | -3472.500000 | -3424.000000 | 0/4 | 1.002298 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 4 | 13.104166 | 22.208333 | -9.104167 | -4.375000 | -9.104167 | 31.911682 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.350191 |
| branches | 4 | 267.291667 | 486.437500 | -219.145833 | -323.000000 | -219.145833 | 727.272049 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 1.483168 |
| cpu_cycles | 4 | 6087.541667 | 16492.750000 | -10405.208333 | -7942.208333 | -10405.208333 | 27022.387467 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| instructions | 4 | 2295.020833 | 4093.000000 | -1797.979167 | -2070.083334 | -1797.979167 | 6711.581972 | 1 | 2 | 0.000000 | 0.000000 | 0/0 | 2.107725 |
| l1i_read_access | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 4 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
