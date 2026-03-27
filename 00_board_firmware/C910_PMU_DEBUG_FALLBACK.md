# C910 PMU 调试总结与 Fallback 方案

Date: 2026-03-03
Board: Milk-V Meles (TH1520 / C910)

## 1) 目标与结论

目标：让 `rdcycle/rdinstret` 在 C910 上可用，并用于微架构实验计时。  

最终结论（当前阶段）：
- `rdcycle/rdinstret` 在 **M-mode 自测**都不递增（delta=0）。
- 已排除 OpenSBI 可控范围内的主要 PMU/CSR 配置问题。
- 最可能原因是 **更低层门控/安全域/芯片策略**导致 PMU 计数路径被冻结（非 Linux S-mode 单独问题）。

因此实验建议改为：`perf_event` 优先，`time`/`clock_gettime` 兜底。

---

## 2) 一路调试历程（摘要）

### 阶段 A：权限与 inhibit 基础项
- 放开 `MCOUNTEREN/SCOUNTEREN`，清理 `MCOUNTINHIBIT` 对 CY/IR 的抑制。
- 结果：用户态/内核态仍 `delta=0`。

### 阶段 B：per-hart 生效
- 将计数器放行逻辑从仅 cold boot hart 扩展为每个 hart 都执行。
- 结果：仍 `delta=0`。

### 阶段 C：运行期 stop 回写防护
- 在 OpenSBI PMU stop 路径中保护 fixed counters（0/2）不再被 inhibit。
- 结果：仍 `delta=0`。

### 阶段 D：T-Head 私有 PMU 门控全开
- 打开 `MHPMCR/MHPMSR/MHPMER/SHPMCR/SHPMSR/SHPMER/SHPMINHIBIT` 等。
- 启用 `THEAD_PMU` quirk 后，`Platform PMU Device` 变为 `thead,c900-pmu`。
- 结果：仍 `delta=0`。

### 阶段 E：M-mode 直接探针（关键）
- 在 OpenSBI 中直接测 `mcycle/minstret` 前后差值。
- 结果：`mcycle_delta=0, minstret_delta=0`。
- 结论：问题不只是 Linux；M-mode 也不计数。

### 阶段 F：深探针
- 增加 `SCYCLE/SHPMCOUNTER3/TIME` 观测：
  - `scycle_delta=0`
  - `shpmcounter3_delta=0`
  - `time_delta>0`
- 说明 CPU 在跑、timer 正常，仅 PMU/counter 路径冻结。

### 阶段 G：按手册固定映射与复位流程
- 显式编程 `mhpmevent3..31` 固定映射。
- 显式清零 `mcycle/minstret/mhpmcounter3..31` 后再放开 inhibit。
- 结果：仍 0。

### 阶段 H：补齐 light-c910 SPL 的 performance 状态
- 强制 `smpen/mccr2/mhcr/mxstatus/mhint/mhint2/mhint4`。
- 配置值到位，结果仍 0。

---

## 3) 当前已确认状态（关键日志含义）

- `Platform PMU Device: thead,c900-pmu`：PMU 设备已注册。
- `MCOUNTEREN/SCOUNTEREN`：权限已放开。
- `MCOUNTINHIBIT`：关键位已按手册放开。
- `MHPMCR/MHPMSR/MHPMER/SHPM*`：私有门控已设置。
- 但：
  - `mcycle_delta=0`
  - `minstret_delta=0`
  - `scycle_delta=0`
  - `shpmcounter3_delta=0`
  - `time_delta>0`

结论：OpenSBI 层可控项基本已排空；剩余疑点在更低层硬件/安全路径。

---

## 4) Fallback 总方案（实验可落地）

建议采用 **分层计时抽象**：

1. `rdcycle`（若可用）  
2. `perf_event` 的 `PERF_COUNT_HW_CPU_CYCLES`（首选 fallback）  
3. `rdtime` / `clock_gettime(CLOCK_MONOTONIC_RAW)`（最终兜底）

并在程序启动时做自检：谁有增量就选谁。

---

## 5) 颗粒度与 rdcycle 的差异（重点）

| 方案 | 计量对象 | 理论颗粒度 | 实际开销/噪声 | 适用性 |
|---|---|---|---|---|
| `rdcycle` | 核心周期 | 1 cycle | 极低 | 最理想（当前不可用） |
| `perf_event: CPU_CYCLES` | 周期计数（内核统计） | 接近周期级 | syscall/read/ioctl 有额外开销；调度影响显著 | 推荐首选 fallback |
| `rdtime` | 平台时间基准（本板 3MHz） | ~333ns/tick | 低 | 粗粒度，需放大工作负载 |
| `clock_gettime` | OS 提供时间戳 | API 为 ns，但受 clocksource 分辨率影响 | 调用开销 + 调度噪声 | 通用兜底 |

### 5.1 量化理解“颗粒度差异”

- 已知本板 `aclint-mtimer @ 3000000Hz`，即 `rdtime` 每 tick 约 `333.3ns`。
- 若核心频率按 `1.5GHz` 粗估，`1 cycle ≈ 0.667ns`，则：
  - `rdcycle` 的 1 个计数单位约为 `0.667ns`；
  - `rdtime` 的 1 个计数单位约等于 `~500 cycles`。
- 这意味着：`rdtime` 在单次微操作（几十到几百 cycles）上会出现明显量化台阶，很多小差异会直接“看不见”。

### 与 `rdcycle` 的核心差异

- `rdcycle` 适合看“几十个周期”的细节（如 L1 hit vs L2 hit）。
- `perf_event` 常可替代，但读数路径更重、受调度影响，需要统计学处理。
- `rdtime/clock_gettime` 对“单次 cache access”太粗；必须把工作放大到微秒级再测。

### 5.2 fallback 的建议观测窗口（经验值）

- `rdcycle`：可直接测单次或极短序列（cycle 级结论）。
- `perf_event`：建议每次测量窗口至少 `10^3 ~ 10^5` 条指令规模，减少 read/syscall 固定成本占比。
- `rdtime`：建议单次窗口至少 `10us`（约 30 ticks）以上再做对比。
- `clock_gettime`：建议单次窗口至少 `20us` 以上，并配合多轮统计。

---

## 6) 用 fallback 做微架构实验的改造粒度

### 6.1 对 cache/timing 实验的改造

若使用 `rdtime/clock_gettime`，单次访问差异会被量化噪声淹没。需要：

- 将单次操作放大为循环批量（例如 `10^4 ~ 10^6` 次）。
- 测“总时间差”，再除以次数得到平均。
- 做 baseline（空循环）并相减。
- 固定 CPU（`taskset`），尽量减少迁移/抢占。

### 6.2 统计方法建议

- 每组至少 100~1000 轮；
- 用 median / trimmed-mean，不用单次最小值；
- 同时记录 p50/p90/p99；
- 对 hit/miss 判别，用分布分离而不是单点阈值。

### 6.3 何时必须放弃“周期级”结论

- 当只能拿到 `rdtime/clock_gettime` 时，不应声称“精确多少 cycle”；
- 只能给“相对延迟变化趋势”和“统计显著差异”。

---

## 7) 推荐实现：统一计时抽象

建议新增一个计时后端选择器：

```c
enum timer_backend {
    TIMER_RDCYCLE,
    TIMER_PERF_CYCLES,
    TIMER_RDTIME,
    TIMER_CLOCK_MONO_RAW,
};
```

启动时做 probe：

1. 读两次 `rdcycle`，若 delta>0 -> `TIMER_RDCYCLE`
2. 尝试 `perf_event_open(PERF_COUNT_HW_CPU_CYCLES)`，若可读且增量>0 -> `TIMER_PERF_CYCLES`
3. `rdtime` 可用则选 `TIMER_RDTIME`
4. 最后 fallback 到 `clock_gettime`

---

## 8) 实验启动建议（可直接执行）

1. 保留当前 OpenSBI 版本作为“已排除 M-mode 软件问题”的基线证据。  
2. 新实验默认使用 `perf_event` 后端。  
3. 对超细粒度实验（cache hit/miss）采用“批量放大 + 统计分布”。  
4. 文档和图表中明确标注计时后端，避免与 `rdcycle` 结果混淆。

---

## 9) 最终总结

- 本轮调试已覆盖 C910 PMU 在 OpenSBI 层面的关键路径：权限、inhibit、私有门控、固定映射、计数器初始化、per-hart、运行期 stop、防抖探针。
- 证据一致指向：**计数器冻结发生在 OpenSBI 可控层以下**。
- 工程上应转入 fallback 计时方案，保证 C910 相关实验可以继续推进。
