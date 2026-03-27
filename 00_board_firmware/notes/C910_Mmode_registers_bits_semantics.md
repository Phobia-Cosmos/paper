# C910 register bit semantics (from manual excerpt 16.1.7 to 16.1.10)

Source basis:
- The content is organized only from the excerpt you provided.
- The excerpt lists field names and 0/1 (or enum) meanings, but usually does not give exact bit positions.
- Most registers here are 64-bit and M-mode accessible as described below.

## CSR instruction format (how to access these registers)

Use standard RISC-V CSR instructions:

| Instruction | Format | Meaning |
|---|---|---|
| `csrr` | `csrr rd, csr` | Read CSR |
| `csrw` | `csrw csr, rs1` | Write CSR |
| `csrs` | `csrs csr, rs1` | Set CSR bits (`csr = csr OR rs1`) |
| `csrc` | `csrc csr, rs1` | Clear CSR bits (`csr = csr AND ~rs1`) |
| `csrrw` | `csrrw rd, csr, rs1` | Atomic read/write |
| `csrrs` | `csrrs rd, csr, rs1` | Atomic read and set |
| `csrrc` | `csrrc rd, csr, rs1` | Atomic read and clear |
| `csrrwi/csrrsi/csrrci` | immediate variants | Immediate forms |

Example:

```asm
csrr  t0, mxstatus
csrw  mhcr, t1
csrs  mhint, t2
csrc  mhint, t2
```

Access note from excerpt:
- For listed M-mode extension registers, access in non-M-mode causes illegal instruction exception.
- `mrvbr` is M-mode read-only.

---

## 1) `mxstatus` (M-mode extension status register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `PMDU` | `0` | Performance counters are allowed to count in U-mode |
| `PMDU` | `1` | Performance counters are not allowed to count in U-mode |
| `PMDS` | `0` | Performance counters are allowed to count in S-mode |
| `PMDS` | `1` | Performance counters are not allowed to count in S-mode |
| `PMDM` | `0` | Performance counters are allowed to count in M-mode |
| `PMDM` | `1` | Performance counters are not allowed to count in M-mode |
| `PMP4K` | `0/1` | C910 minimum PMP granularity is fixed at 4 KB and is not affected by this bit |
| `MM` | `0` | Misaligned accesses are unsupported and cause misaligned exceptions |
| `MM` | `1` | Misaligned accesses are supported by hardware (default on C910) |
| `UCME` | `0` | Extended cache instructions cannot execute in U-mode (instruction exception may occur) |
| `UCME` | `1` | Extended cache instructions can execute in U-mode |
| `CLINTEE` | `0` | Supervisor software/timer interrupts initiated by CLINT are not responded to |
| `CLINTEE` | `1` | Supervisor software/timer interrupts initiated by CLINT can be responded to |
| `MHRD` | `0` | Hardware writeback is performed on TLB miss |
| `MHRD` | `1` | Hardware writeback is not performed after TLB miss |
| `INSDE` | `0` | D-cache is snooped after I-cache miss |
| `INSDE` | `1` | D-cache is not snooped after I-cache miss |
| `MAEE` | `0` | MMU address attributes are not extended |
| `MAEE` | `1` | MMU PTE address attributes are extended (page attributes configurable) |
| `THEADISAEE` | `0` | Using C910 extended instruction sets causes instruction exception |
| `THEADISAEE` | `1` | C910 extended instruction sets are enabled |
| `PM` | `2'b00` | CPU runs in U-mode |
| `PM` | `2'b01` | CPU runs in S-mode |
| `PM` | `2'b11` | CPU runs in M-mode (reset mode) |

---

## 2) `mhcr` (M-mode hardware configuration register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `IE` | `0` | I-cache disabled |
| `IE` | `1` | I-cache enabled |
| `DE` | `0` | D-cache disabled |
| `DE` | `1` | D-cache enabled |
| `WA` | `0` | Data cache write non-allocate mode |
| `WA` | `1` | Data cache write allocate mode |
| `WB` | `0` | Data cache write-through mode |
| `WB` | `1` | Data cache writeback mode |
| `WB` | fixed | C910 supports only writeback mode; bit is fixed to `1` |
| `RS` | `0` | Return stack disabled |
| `RS` | `1` | Return stack enabled |
| `BPE` | `0` | Branch prediction disabled |
| `BPE` | `1` | Branch prediction enabled |
| `BTB` | `0` | Branch target prediction disabled |
| `BTB` | `1` | Branch target prediction enabled |
| `IBPE` | `0` | Indirect branch prediction disabled |
| `IBPE` | `1` | Indirect branch prediction enabled |
| `WBR` | `0` | Write burst transfer unsupported |
| `WBR` | `1` | Write burst transfer supported |
| `WBR` | fixed | Fixed to `1` by default on C910; cannot be modified |
| `L0BTB` | `0` | Level-1 branch target prediction disabled |
| `L0BTB` | `1` | Level-1 branch target prediction enabled |
| `SCK` | `N` | System clock / CPU clock ratio is `SCK + 1`; configured during reset and immutable afterward |

---

## 3) `mcor` (M-mode hardware operation register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `CACHE_SEL` | `2'b01` | Select I-cache |
| `CACHE_SEL` | `2'b10` | Select D-cache |
| `CACHE_SEL` | `2'b11` | Select both I-cache and D-cache |
| `INV` | `0` | Do not invalidate cache |
| `INV` | `1` | Invalidate cache |
| `CLR` | `0` | Do not write dirty entries out of chip |
| `CLR` | `1` | Write dirty entries out of chip |
| `BHT_INV` | `0` | Do not invalidate BHT data |
| `BHT_INV` | `1` | Invalidate BHT data |
| `BTB_INV` | `0` | Do not invalidate BTB data |
| `BTB_INV` | `1` | Invalidate BTB data |
| `IBP_INV` | `0` | Do not invalidate IBP data |
| `IBP_INV` | `1` | Invalidate IBP data |

Operational status behavior from excerpt:
- The invalidate and dirty-clear bits above are set to `1` while operation is in progress, then return to `0` when complete.

---

## 4) `mccr2` (M-mode L2 cache control register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `RFE` | `0` | On L2 miss, data is not allocated/written back into L2 |
| `RFE` | `1` | On L2 miss, data is allocated/written back into L2 |
| `L2EN` | `0` | L2 cache disabled |
| `L2EN` | `1` | L2 cache enabled |
| `L2EN` | fixed | Fixed to `1` on C910 |
| `DLTNCY` | `0` | L2 data RAM access cycle = 1 |
| `DLTNCY` | `1` | L2 data RAM access cycle = 2 |
| `DLTNCY` | `2` | L2 data RAM access cycle = 3 |
| `DLTNCY` | `3` | L2 data RAM access cycle = 4 |
| `DLTNCY` | `4` | L2 data RAM access cycle = 5 |
| `DLTNCY` | `5` | L2 data RAM access cycle = 6 |
| `DLTNCY` | `6` | L2 data RAM access cycle = 7 |
| `DLTNCY` | `7` | L2 data RAM access cycle = 8 |
| `DSETUP` | `0` | No additional setup cycle for L2 data RAM |
| `DSETUP` | `1` | One additional setup cycle for L2 data RAM |
| `TLTNCY` | `0` | L2 tag RAM access cycle = 1 |
| `TLTNCY` | `1` | L2 tag RAM access cycle = 2 |
| `TLTNCY` | `2` | L2 tag RAM access cycle = 3 |
| `TLTNCY` | `3` | L2 tag RAM access cycle = 4 |
| `TLTNCY` | `4` | L2 tag RAM access cycle = 5 |
| `TSETUP` | `0` | No additional setup cycle for L2 tag RAM |
| `TSETUP` | `1` | One additional setup cycle for L2 tag RAM |
| `IPRF` | `0` | L2 instruction prefetch disabled |
| `IPRF` | `1` | Prefetch 1 cache line |
| `IPRF` | `2` | Prefetch 2 cache lines |
| `IPRF` | `3` | Prefetch 3 cache lines |
| `TPRF` | `0` | L2 TLB prefetch disabled |
| `TPRF` | `1` | L2 TLB prefetch enabled |

---

## 5) `mhint` (M-mode implicit operation register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `DPLD` | `0` | D-cache prefetch disabled |
| `DPLD` | `1` | D-cache prefetch enabled |
| `AMR` | `0` | L1 write-allocate policy follows page attribute `WA` |
| `AMR` | `1` | For continuous stores, later store lines are no longer allocated into L1 cache |
| `IPLD` | `0` | I-cache prefetch disabled |
| `IPLD` | `1` | I-cache prefetch enabled |
| `LPE` | `0` | Loop acceleration disabled |
| `LPE` | `1` | Loop acceleration enabled |
| `IWPE` | `0` | I-cache way prediction disabled |
| `IWPE` | `1` | I-cache way prediction enabled |
| `SRE` | `0` | Single retirement mode disabled |
| `SRE` | `1` | Single retirement mode enabled |
| `D_DIS` | `0` | D-cache prefetches 2 cache lines (default) |
| `D_DIS` | `1` | D-cache prefetches 4 cache lines |
| `D_DIS` | `2` | D-cache prefetches 8 cache lines |
| `D_DIS` | `3` | D-cache prefetches 16 cache lines |
| `L2PLD` | `0` | L2 cache prefetch disabled |
| `L2PLD` | `1` | L2 cache prefetch enabled |
| `L2_DIS` | `0` | L2 prefetches 8 cache lines |
| `L2_DIS` | `1` | L2 prefetches 16 cache lines |
| `L2_DIS` | `2` | L2 prefetches 32 cache lines |
| `L2_DIS` | `3` | L2 prefetches 64 cache lines |
| `NO_SPEC` | `0` | Spec-fail prediction disabled |
| `NO_SPEC` | `1` | Spec-fail prediction enabled |
| `L2STPLD` | `0` | L2 store prefetch disabled |
| `L2STPLD` | `1` | L2 store prefetch enabled |
| `TLB_BROAD_DIS` | `0` | `sfence.vma` is broadcast to other cores |
| `TLB_BROAD_DIS` | `1` | `sfence.vma` is not broadcast to other cores |
| `FENCERW_BROAD_DIS` | `0` | `fence` is broadcast to other cores |
| `FENCERW_BROAD_DIS` | `1` | `fence` is not broadcast to other cores |
| `FENCEI_BROAD_DIS` | `0` | `fence.i` is broadcast to other cores |
| `FENCEI_BROAD_DIS` | `1` | `fence.i` is not broadcast to other cores |

Notes:
- L2 prefetch is based on L1 prefetch behavior.
- The `*_BROAD_DIS` fields are invalid in single-core mode.

---

## 6) `mrvbr` (M-mode reset vector base address register, 64-bit, M-mode RO)

| Field | Value | Semantics |
|---|---|---|
| `Reset vector base` | address | Reset exception vector base address for one core |

---

## 7) `mcounterwen` (S-mode counter write-enable register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `bit[n]` | `1` | S-mode writes to corresponding `shpmcounter[n]` are allowed |
| `bit[n]` | `0` | S-mode writes to corresponding `shpmcounter[n]` are blocked and cause instruction exception |

---

## 8) `mcounterinten` (M-mode event interrupt-enable register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `bit[n]` | `1` | Interrupt is triggered when corresponding `mhpmcounter[n]` overflows |
| `bit[n]` | `0` | No interrupt when corresponding `mhpmcounter[n]` overflows |

---

## 9) `mcounterof` (M-mode event overflow mark register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `bit[n]` | `1` | Corresponding `mhpmcounter[n]` overflow happened |
| `bit[n]` | `0` | Corresponding `mhpmcounter[n]` did not overflow |

Naming note:
- In your excerpt, section title 16.1.7.9 shows `mcounteren`, but the body description uses `mcounterof`.

---

## 10) `mcins` (M-mode cache instruction register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `R` | `0` | Do not initiate cache read access |
| `R` | `1` | Initiate cache read access |

---

## 11) `mcindex` (M-mode cache access index register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `RID` | `0` | Access I-cache tag RAM |
| `RID` | `1` | Access I-cache data RAM |
| `RID` | `2` | Access D-cache tag RAM |
| `RID` | `3` | Access D-cache data RAM |
| `RID` | `4` | Access L2 cache tag RAM |
| `RID` | `5` | Access L2 cache data RAM |
| `RID` | `12` | Access D-cache LD tag RAM |
| `WAY` | implementation-defined | Select cache way |
| `INDEX` | implementation-defined | Select cache index |

---

## 12) `mcdata0/1` (M-mode cache data registers, 64-bit each, M-mode RW)

`mcdata0/1` return cache content. Meaning depends on RAM type:

| RAM type | `CDATA` mapping |
|---|---|
| ICACHE TAG | `CDATA0[39:12] = TAG`, `CDATA0[0] = VALID` |
| ICACHE DATA | `CDATA0-CDATA1 = 128-bit DATA` |
| DCACHE TAG | `CDATA0[39:12] = TAG`, `CDATA0[2] = DIRTY`, `CDATA0[1] = SHARED`, `CDATA0[0] = VALID` |
| DCACHE DATA | `CDATA0-CDATA1 = 128-bit DATA` |
| L2CACHE TAG | `CDATA0[39:12] = TAG`, `CDATA0[1] = DIRTY`, `CDATA0[0] = VALID` |
| L2CACHE DATA | `CDATA0-CDATA1 = 128-bit DATA` |

---

## 13) `mcpuid` (M-mode CPU model register)

| Field | Value | Semantics |
|---|---|---|
| CPU model ID fields | product-dependent | Stores CPU model; reset value depends on product |

---

## 14) `mapbaddr` (on-chip bus base address register)

| Field | Value | Semantics |
|---|---|---|
| On-chip base address fields | integration-dependent | Stores base addresses of on-chip CLINT/PLIC register blocks |

---

## 15) `msmpr` (snoop listening enable register, 64-bit, M-mode RW)

| Field | Value | Semantics |
|---|---|---|
| `SMPEN` (bit 0) | `0` | Core cannot process snoop requests; L2 masks snoop requests to this core (reset value) |
| `SMPEN` (bit 0) | `1` | Core can process snoop requests; L2 sends snoop requests to this core |
| bits `[63:1]` | reserved | Reserved |

Operational requirements in excerpt:
- Before core power-off, set `SMPEN = 0`.
- After core power-on, set `SMPEN = 1` before enabling D-cache and MMU.
- `SMPEN` must stay `1` during normal execution (including WFI), otherwise unexpected behavior may occur.

---

## Mentioned registers checklist

- `mxstatus`
- `mhcr`
- `mcor`
- `mccr2`
- `mhint`
- `mrvbr`
- `mcounterwen`
- `mcounterinten`
- `mcounterof` (excerpt title may show `mcounteren`)
- `mcins`
- `mcindex`
- `mcdata0/1`
- `mcpuid`
- `mapbaddr`
- `msmpr`
- Related counters referenced: `shpmcounter[n]`, `mhpmcounter[n]`
