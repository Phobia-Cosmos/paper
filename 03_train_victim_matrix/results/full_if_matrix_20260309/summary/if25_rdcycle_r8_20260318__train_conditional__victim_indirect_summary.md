# Summary: if25_rdcycle_r8_20260318__train_conditional__victim_indirect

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
| train_conditional__victim_indirect | 8 | 1147702.681641 | 1146529.062500 | 1173.619141 | 664.906250 | 896.213542 | 2411.831976 | 5 | 3 | 1345.500000 | 1063.000000 | 7/1 | 0.998943 |

## Perf Corroboration

| metric | count | control mean | attack mean | delta mean(c-a) | delta median | delta trim-mean | delta std | pos | neg | p50 delta avg | p50 delta median | p50 p/n | ratio(a/c) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| branch_misses | 8 | 18.062500 | 14.416667 | 3.645833 | 10.875000 | 4.513889 | 28.756332 | 4 | 3 | 0.000000 | 0.000000 | 0/0 | 1.408516 |
| branches | 8 | 152.958333 | 375.979167 | -223.020833 | -331.916667 | -222.472222 | 430.531303 | 2 | 5 | 0.000000 | 0.000000 | 0/0 | 0.767525 |
| cpu_cycles | 8 | 7735.406250 | 29514.041667 | -21778.635417 | -25868.875000 | -24042.236111 | 20251.235732 | 2 | 6 | 0.000000 | 0.000000 | 0/0 | 1.534964 |
| instructions | 8 | 1891.645833 | 6884.916667 | -4993.270833 | -5607.625000 | -5489.444444 | 4600.147283 | 1 | 7 | 0.000000 | 0.000000 | 0/0 | 0.936957 |
| l1i_read_access | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
| l1i_read_miss | 8 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0 | 0 | 0.000000 | 0.000000 | 0/0 | 0.000000 |
