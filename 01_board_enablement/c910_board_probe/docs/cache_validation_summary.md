# Cache Instruction + Latency Test Summary (C910)

> 历史说明（2026-03-16）  
> 本文档记录的是**早期板级验证结果**，其中关于 `rdcycle` 不可用、只能退回 `rdtime/perf read` 的结论，已经被后续“官方固件 + perf+mmap+rdcycle”路径取代。  
> 当前活跃实验请优先参考：
>
> - `docs/01_cache_enablement_summary_20260316.md`
> - `../../02_channels_and_primitives/`
> - `../../03_train_victim_matrix/`

Date: 2026-02-26
Board: 77-riscv (C910)

## 1) Cache instruction ioctl tests (S-mode via cache_ops.ko)

### OK (executed successfully)
- D-Cache: CALL, IALL, CIALL
- D-Cache VA-based: CVA, IVA, CIVA, CVAL1
- D-Cache PA-based: CPA, IPA, CIPA
- I-Cache: IALL, IALLS, IVA, IPA
- L2 Cache: CALL

### Disabled (known to hang the board)
- L2CACHE.IALL
- L2CACHE.CIALL

Notes:
- L2CACHE.IALL/CIALL are blocked in the kernel module (return -EOPNOTSUPP) to avoid deadlocks.
- All other cache ops listed above ran under sudo via /dev/cache_ops.

## 2) Cache latency test (cache_sidechannel/cache_latency)

Command:
- ./cache_latency 200000

Results:
- L1  : 3.17 cycles/access
- L2  : 53.21 cycles/access
- MEM : 11.27 cycles/access

Issues observed:
- L2 latency > MEM latency is likely an artifact of the current measurement.
- The MEM path is warm because the eviction loop touches the same buffer used for measurement.

## 3) Prime+Probe test (cache_sidechannel/prime_probe)

Command:
- ./prime_probe

Results:
- Victim hit cycles : 23168
- Victim miss cycles: 15332

Issues observed:
- Hit > miss is inverted, likely because the eviction set is not truly same-set.
- C910 L1 D-cache is PIPT; without hugepages, VA stride=32KB is not guaranteed same-set.

## 4) Updated perf-based latency results (77-riscv)

### cache_latency_detail (perf, 200000 iters)
- L1D hit (warm L1): 3.16 cycles/access
- L1D miss (cold L1, L2 hit): 3.17 cycles/access
- L2 hit (warm L2, cold L1): 57.43 cycles/access
- MEM (L2 miss -> DRAM): 274.60 cycles/access
- L1I hit (warm I): 14870 cycles
- L1I miss (after icache.iall): 15868 cycles

### strict L2 hit + L1 miss (l2_hit_l1_miss)
- iters=50: 15.24 cycles/access
- iters=200: 16.70 cycles/access
- iters=500: 15.12 cycles/access

Notes:
- The strict L2 hit test gives a more realistic L2-hit latency (15–17 cycles).
- cache_latency_detail's L2 hit is inflated due to larger working set and pointer-chase overhead.

## Recommended follow-ups
1) Use hugepages to ensure VA[14:6] == PA[14:6], then re-run Prime+Probe.
2) Split eviction buffer vs measurement buffer in cache_latency to avoid warm MEM effects.
3) Add multiple-load averaging in prime_probe to reduce perf overhead noise.

## 5) Test methodology (final)

### L1D hit
- Warm L1 by touching the target buffer.
- Measure cycles over a randomized pointer-chase pass.

### L1D miss (L2 hit)
- Clear L1 with `dcache.ciall` via /dev/cache_ops.
- Measure same pointer-chase pass; data should still reside in L2.

### L2 hit (strict)
- Warm a working set that fits in L2 but exceeds L1.
- For each measurement iteration: clear L1, then measure a single pass over the working set.
- Implemented in `l2_hit_l1_miss.c` to avoid L1 re-warming bias.

### MEM (L2 miss -> DRAM)
- Touch a large eviction buffer (>= 16MB) to evict L2.
- Clear L1 and measure the target buffer pass.

### L1I hit/miss
- Warm instruction path by calling a large function body.
- Use `icache.iall`, then re-measure the call latency.

## 6) rdcycle/rdinstret status (77-riscv)

### Observations
- `scounteren` is enabled on all CPUs (0x7 after module update).
- `rdcycle` and `rdinstret` do not increment in kernel or user mode (delta=0).
- User-mode direct `rdcycle` still returns constant values.

### Likely cause
- M-mode disables counters using `mcountinhibit` or does not set `mcounteren`.
- Linux (S-mode) cannot read or override these M-mode CSRs.

### How to enable rdcycle
1) **OpenSBI / firmware patch (recommended)**
   - In M-mode init, clear inhibit bits and allow counters:
     - `mcountinhibit &= ~((1<<0)|(1<<2));` (CY, IR)
     - `mcounteren |= (1<<0)|(1<<2);`
2) **U-Boot stage** (if available in M-mode)
   - Apply the same CSR updates before handing off to Linux.
3) **SBI PMU extension** (alternative)
   - Use SBI PMU calls to read counters if firmware supports it, instead of `rdcycle`.

If M-mode updates are applied, user-mode should start seeing rdcycle increments
once `scounteren` is set (already handled by `counter_check.ko`).
