# 现阶段实验与代码总览（供代码整理 / 迁移前 review）

> 更新时间：2026-03-23  
> 目标：把到目前为止已经做过的**计时后端 / 大页 / cache_ops 依赖 / L1/L2 Prime+Probe**相关实验统一梳理清楚，方便后续把有效代码迁到新目录。

---

## 0. 本文范围与结论分级

本文分两类信息：

1. **本轮已经在 `lab-riscv` 上重新实测并保存日志的内容**  
   这部分结论可信度最高，且都能指到保存结果目录。
2. **仓库中已有、但本轮主要作为辅助/背景使用的实验代码**  
   这部分我会标清楚“用途”和“当前是否已经重新实测”。

另外，**FR/Flush+Reload** 虽然你前面提到做过，但当前仓库里我还没有整理出一套和这次 PP 一样清晰的“代码入口 + 结果目录 + 摘要文档”三件套，所以本文**先聚焦 PP / timer / huge page / no-cache-ops** 这一条线。

---

## 1. 当前已经确认的板级环境

开发板（`lab-riscv`）当前已确认：

- 主机：`revyos-meles`
- 内核：`Linux 6.6.119-th1520`
- 架构：`riscv64`
- CPU：`thead,c910`
- 共享 L2：`1 MiB / 16-way / 1024 sets / 64B line`
- THP：可用，大小 `2 MiB`
- HugeTLB：可用；本轮曾配置 `HugePages_Total=4`
- 当前 perf 相关 sysctl：
  - `perf_event_paranoid=2`
  - `perf_user_access=1`

### 这两个 perf sysctl 对当前代码的实际含义

当前板子上已经确认：

- **裸 `rdcycle` / `rdinstret`**：默认直接读会 trap
- **经过 `perf_event_open + mmap + enable` 之后**：
  - `rdcycle` 可以在当前进程里读
  - `rdinstret` 也可以在当前进程里读
- **不需要额外 sudo/root 预配置**（在当前 sysctl 值不变的前提下）

换句话说：

- “raw CSR 直接读” 与 “我们现在程序里用的 perf-assisted backend” 不是一回事。
- 我们当前实验里名义上的 `rdcycle` backend，实质上是**通过 perf 先打开访问路径**，然后再在进程内读 `rdcycle`。

---

## 2. 到目前为止，分别用哪些方法测试了哪些东西？

下面先给总表，再在后面展开。

### 2.1 总表

| 类别 | 方法 | 目标 | 结果 | 代码入口 | 结果目录 |
|---|---|---|---|---|---|
| Timer/权限 | raw `rdcycle`/`rdinstret`/`rdtime` 探测 | 看哪些 CSR 能直接读 | `rdcycle`/`rdinstret` 默认 trap；`rdtime` 可用 | `src/exp_probe_capabilities.c`, `src/timer_backend.c` | 无单独目录；输出已记录到后续总结 |
| Timer/权限 | perf-assisted `rdcycle` | 看普通用户能否启用 `rdcycle` backend | **可以**，无需 sudo | `src/timer_backend.c` | `results/item17_rdtime_nocacheko_20260322/`、`results/l1pp_rdtime_nocacheops_20260322/` |
| Timer/权限 | perf-assisted `rdinstret`（临时程序） | 看 `rdinstret` 是否也能通过 perf 打开 | **可以**，无需 sudo | 临时程序，未正式入 repo | 暂未单独落盘到 repo |
| L2 PP | THP + `rdcycle` + `cache_ops` | L2 Prime+Probe 正控 | **可行，分离强** | `src/exp_l2_prime_probe.c` | `results/l2pp_real_hw_20260322/` |
| L2 PP | HugeTLB + `rdcycle` + `cache_ops` | L2 Prime+Probe 正控 | **可行，分离强** | 同上 | 同上 |
| L2 PP | THP + `rdtime` + `cache_ops` | 看低分辨率 timer 下是否还能分开 | **可行，但更挑 set** | 同上 | `results/l2pp_real_hw_20260322/` |
| L2 PP | HugeTLB + `rdtime` + `cache_ops` | 同上 | **可行，但更挑 set** | 同上 | 同上 |
| L2 PP | THP + `rdcycle` + 非 `cache_ops` prep | 去掉 `/dev/cache_ops` 依赖 | **可行** | 同上 | `results/l2pp_nocacheops_20260322/` |
| L2 PP | HugeTLB + `rdcycle` + 非 `cache_ops` prep | 同上 | **可行** | 同上 | 同上 |
| L2 PP | THP + `rdtime` + 非 `cache_ops` prep | 最苛刻组合之一 | **可行，但更敏感** | 同上 | `results/l2pp_nocacheops_rdtime_20260322/` |
| L2 PP | HugeTLB + `rdtime` + 非 `cache_ops` prep | 同上 | **可行，但更敏感，常需换 set** | 同上 | 同上 |
| L1 I-cache PP | 既有 `rdcycle` + `cache_ops` 路线（历史基线） | L1 I-cache PP 正控与扩展试验 | 已知可做；本轮不是主要补测对象 | `src/exp_icache_target_states_pp*.c` | 历史散落结果较多，本文不逐一展开 |
| L1 I-cache PP | `rdtime` + 非 `cache_ops`（重新补测） | 看 L1 在更弱条件下是否仍可观察 | **可行** | 现有源文件的 rdtime 派生版，基于 `exp_icache_target_states_pp*.c` | `results/l1pp_rdtime_nocacheops_20260322/` |
| L1 I-cache / frontend 辅助 | pattern same/alt/thrash | 看 frontend / I$ set pressure 是否可见 | 辅助 sanity-check，用于理解前端行为 | `src/exp_icache_frontend.c` | `results/exp_icache_frontend.txt` |
| L1 D-cache 辅助 | eviction set / Prime-Evict-Probe 风格实验 | D-cache evset 与基础时延对比 | 辅助实验；还不是最终版 L1 D-cache PP 总结 | `src/exp_dcache_evset.c` | `results/manual_20260304_evset/` |

---

## 3. Timer / perf / CSR 访问这条线目前测了什么

### 3.1 直接 CSR 可用性探测

#### 方法
使用：
- `rdcycle`
- `rdinstret`
- `rdtime`

直接做用户态探测。

#### 代码
- `02_channels_and_primitives/src/exp_probe_capabilities.c`
- `02_channels_and_primitives/src/timer_backend.c`

#### 当前结论
在当前板子上：

- `rdcycle`：**默认直接读不可用**（trap）
- `rdinstret`：**默认直接读不可用**（trap）
- `rdtime`：**默认可用**

#### 关键代码位置（建议优先 review）
- `src/exp_probe_capabilities.c`
  - `print_counter_probe()`：`26`
  - `main()`：`56`
  - 读取 `perf_event_paranoid`：`70-74`
  - 调用 `timer_init()`：`80`
- `src/timer_backend.c`
  - `read_rdcycle()`：`87`
  - `read_rdtime()`：`101`
  - `timer_backend_probe_rdcycle()`：`233`
  - `timer_backend_probe_rdinstret()`：`248`
  - `timer_backend_probe_rdtime()`：`263`

---

### 3.2 perf-assisted `rdcycle`

#### 方法
先开：
- `perf_event_open(PERF_COUNT_HW_CPU_CYCLES)`
- `mmap()` perf page
- `PERF_EVENT_IOC_ENABLE`

然后在进程内再读 `rdcycle`。

#### 当前结论
- **普通用户可行**
- **不需要 root/sudo 预配置**
- 当前成立的前提是：
  - `perf_event_paranoid=2`
  - `perf_user_access=1`

#### 关键代码位置
- `src/timer_backend.c`
  - `perf_event_open_cycles()`：`124`
  - `timer_backend_enable_rdcycle_via_perf_mmap()`：`159-198`
  - `timer_init_one()`：`331-376`
  - `timer_read()`：`427-452`

#### 本轮保存结果 / 佐证
- `results/item17_rdtime_nocacheko_20260322/SUMMARY.md`
- `results/l1pp_rdtime_nocacheops_20260322/SUMMARY.md`

---

### 3.3 perf-assisted `rdinstret`

#### 方法
与 `rdcycle` 同思路，只是 perf 事件切到：
- `PERF_COUNT_HW_INSTRUCTIONS`

#### 当前结论
- **普通用户可行**
- **经过 perf enable 后，`rdinstret` 可读并且计数增长**

#### 当前代码状态
- 这是通过一个**临时测试程序**验证的，**还没有正式并入 repo**。
- 也就是说：**结论已经有了，但代码还没做正式整理**。

#### 建议
如果后面准备新建目录整理 timer 后端，这个点建议正式落成：
- `timer_backend` 新增 `rdinstret` backend
- 单独给一个 capability/selftest 二进制

---

## 4. L2 Prime+Probe：目前已经验证到什么程度

### 4.1 核心代码

#### 主入口
- `02_channels_and_primitives/src/exp_l2_prime_probe.c`

#### 构建目标
- `bin/exp_l2_prime_probe_thp`
- `bin/exp_l2_prime_probe_hugetlb`

#### 关键代码位置（建议重点 review）
- allocator / build mode：文件顶部到 `alloc_mapping()`
- `parse_timer_backend_arg()`：`178`
- `parse_prep_mode_arg()`：`210`
- `open_cache_ops()`：`270`
- `flush_local_l1_dcache()`：`275`
- `alloc_mapping()`：`583`
- `victim_thread_main()`：`716`
- `main()`：`788`
- 参数解析：`840-843`
- 打开 `/dev/cache_ops`：`875`
- 分配 mapping：`886`
- 输出最终结论：`1009-1011`

#### 这份代码目前已经支持的关键维度
1. allocator：
   - THP
   - HugeTLB
2. timer backend：
   - `auto`
   - `rdcycle`
   - `perf`
   - `rdtime`
   - `clock`
3. prep mode：
   - `cacheops`
   - `fence`
   - `fence_i`
   - `icache_iva`
   - `dcache_cval1`
   - `dcache_civa`

---

### 4.2 L2 PP：`cache_ops` 打开时

#### 方法 A：THP + `rdcycle`
代表命令：
```bash
./bin/exp_l2_prime_probe_thp 200 3 1 2 3 1
```

#### 方法 B：HugeTLB + `rdcycle`
代表命令：
```bash
./bin/exp_l2_prime_probe_hugetlb 200 3 1 2 3 1
```

#### 结果
两者都**可以稳定看到分离**，是当前最强的 L2 正控路径。

#### 保存结果
- `results/l2pp_real_hw_20260322/`
- 摘要：`results/l2pp_real_hw_20260322/SUMMARY_20260322.md`

#### 摘要结论
- THP：control median 约 `128-142`，victim median 约 `2900+`
- HugeTLB：control median 约 `159-174`，victim median 约 `2880+`
- CPU `2/3` 比 `0/1` 更稳
- `probe_slot=1` 更可靠

---

### 4.3 L2 PP：`cache_ops` 打开时 + `rdtime`

#### 方法
- THP：
```bash
./bin/exp_l2_prime_probe_thp 200 3 1 2 3 1 rdtime
```
- HugeTLB：
```bash
./bin/exp_l2_prime_probe_hugetlb 200 4 1 2 3 1 rdtime
```

#### 结果
- **仍然可分离**
- 但因为 `rdtime` 分辨率低很多，所以**更依赖 set 选择**

#### 摘要结论
- THP：control median 常在 `1-2`，victim median `3-6`
- HugeTLB：强 set 上 control median `1`，victim median `5-6`

#### 保存结果
- `results/l2pp_real_hw_20260322/`

---

### 4.4 L2 PP：去掉 `cache_ops` 依赖，仍用 `rdcycle`

#### 方法
把 prep 改成：
- `fence`
- `fence_i`
- `icache_iva`
- `dcache_cval1`
- `dcache_civa`

代表命令：
```bash
./bin/exp_l2_prime_probe_thp 120 3 1 2 3 1 rdcycle <prep_mode>
./bin/exp_l2_prime_probe_hugetlb 120 3 1 2 3 1 rdcycle <prep_mode>
```

#### 结果
- **L2 PP 仍然可做**
- 最强的非 `cache_ops` prep：
  - `fence`
  - `icache_iva`
  - `dcache_cval1`
- 最弱：`dcache_civa`

#### 保存结果
- `results/l2pp_nocacheops_20260322/`
- 摘要：`results/l2pp_nocacheops_20260322/SUMMARY_20260322.md`

---

### 4.5 L2 PP：去掉 `cache_ops` 依赖，再换成 `rdtime`

#### 方法
固定 set 的代表命令：
```bash
./bin/exp_l2_prime_probe_thp 200 3 1 2 3 1 rdtime <prep_mode>
./bin/exp_l2_prime_probe_hugetlb 200 4 1 2 3 1 rdtime <prep_mode>
```

#### 结果
这是目前最苛刻的一条 L2 路线，结论是：

- **可行**
- 但**明显更吃 set / 参数**
- THP 比较稳
- HugeTLB 下很多模式要换 set 才好看

#### 已确认的结论
- THP + `fence` / `fence_i` / `icache_iva`：固定 set 就能看见
- HugeTLB + `fence_i`：固定 set 就能看见
- 其他模式往往需要 sweep set

#### 保存结果
- `results/l2pp_nocacheops_rdtime_20260322/`
- 摘要：`results/l2pp_nocacheops_rdtime_20260322/SUMMARY_20260322.md`
- 额外 item17 汇总：`results/item17_rdtime_nocacheko_20260322/SUMMARY.md`

---

## 5. L1 I-cache Prime+Probe：目前测到了什么

### 5.1 这组代码的性质

L1 这一组不是一个文件，而是一串相关文件：

- `src/exp_icache_target_states_pp.c`：主实验，信息最全
- `src/exp_icache_target_states_pp_singleline_min.c`：更轻量的单线版本，适合快速看 signal
- `src/exp_icache_target_states_pp_singleline_posctrl.c`：只做更简化的正控/对照
- `src/exp_icache_target_states_pp_fifo.c`
- `src/exp_icache_target_states_pp_fifo_splitprobe.c`
- `src/exp_icache_target_states_pp_witness.c`

这些文件总体上都围绕：
- same-set prime
- optional target fetch / fault / speculation
- 再 probe old line / pair line

其中：
- 主文件更适合“完整看方法学”
- `singleline_min` 更适合“快速看有没有 signal”

---

### 5.2 当前最值得 review 的 L1 主文件

#### 文件
- `src/exp_icache_target_states_pp.c`

#### 关键代码位置
- `open_cache_ops()`：`146`
- `flush_icache_all()`：`160`
- `run_cold_measure_batch()`：`535`
- `run_hot_measure_batch()`：`553`
- `run_direct_probe_once()`：`657`
- `run_alias_arm_batch()`：`930`
- `main()`：`1086`
- 打印 direct 分类结果：`1216`
- 打印正控 PP：`1368`
- stronger speculative test（nonbranch victim）：`1513`
- stronger speculative test（RET victim）：`1590`

#### 说明
这份代码内容很多，但就 review 目的来说，可以先只抓三块：

1. **flush / prime / probe 基元**：`160`, `535`, `553`, `657`
2. **same-set 正控**：`1368` 开始
3. **speculative/source-alias 试验**：`930`, `1513`, `1590`

---

### 5.3 L1 I-cache：`rdtime + 非 cache_ops` 重新补测

这是本轮新补的重要部分。

#### 方法
- 显式卸载 `cache_ops` 模块
- 让程序只能走 `fence.i` fallback
- 将现有 L1 I-cache PP 程序切到 `rdtime`

#### 当前代码状态
注意：

- 现有 repo 里的 L1 主程序默认还是偏向 `rdcycle`
- 本轮 `rdtime` 测试用的是**基于现有源文件临时派生的 rdtime 版二进制**
- 也就是说：**结论已经验证，但还没有整理成正式长期保留的源码入口**

具体说，本轮用到的临时派生二进制包括：
- `bin/exp_icache_target_states_pp_rdtime`
- `bin/exp_icache_target_states_pp_singleline_min_rdtime`
- `bin/exp_icache_target_states_pp_singleline_posctrl_rdtime`

它们是从下面这些源文件派生出来的：
- `src/exp_icache_target_states_pp.c`
- `src/exp_icache_target_states_pp_singleline_min.c`
- `src/exp_icache_target_states_pp_singleline_posctrl.c`

目前**这些 rdtime 派生版本还没有被正式写回 repo 的长期源文件结构里**。

---

### 5.4 L1 I-cache：最清楚的一组结果（singleline_min）

#### 方法
代表命令：
```bash
./bin/exp_icache_target_states_pp_singleline_min_rdtime 64 4096 512
```

#### 基础代码
- `src/exp_icache_target_states_pp_singleline_min.c`

#### 关键代码位置
- `open_cache_ops()`：`88`
- `flush_icache_all()`：`94`
- `run_direct_batch()`：`333`
- `collect_alias()`：`428`
- `main()`：`478`
- 输出标题：`580`
- direct-oldline 输出：`586`
- spec-ret-oldline 输出：`591`

#### 实测结果
在 `cache_ops=off`, `timer=rdtime` 下：

```text
[direct-oldline] tx-base=64.172 nx-base=1.375 um-base=-3.188 ctrl_tx-base=2.312
```

#### 解释
- same-set executable target `T_x`：明显正向增大
- NX / unmapped：接近 0 或负值
- different-set control：很小

这说明：

> **L1 I-cache Prime+Probe 在 `rdtime + 非 cache_ops` 下仍然成立，而且这组结果是清楚的。**

#### 保存结果
- `results/l1pp_rdtime_nocacheops_20260322/`
- 摘要：`results/l1pp_rdtime_nocacheops_20260322/SUMMARY.md`

---

### 5.5 L1 I-cache：主程序简版（brief）结果

#### 方法
代表命令：
```bash
EXP_PP_BRIEF=1 ./bin/exp_icache_target_states_pp_rdtime 4000 40 60 2048 256
```

#### 实测重点
- `delta(cold-hot) pair  = 70.175`
- `delta(cold-hot) conf0 = 48.375`
- `delta(cold-hot) conf1 = 40.975`
- `delta(T_x-base) = 35.650` per 256 pair-probes
- different-set control 基本接近平

#### 解释
说明：
- hot/cold 仍可区分
- same-set executable perturbation 仍可观察
- 即使去掉 `cache_ops`，只靠 `fence.i` fallback，也还能做出 L1 I-cache PP

---

### 5.6 `singleline_posctrl`

#### 文件
- `src/exp_icache_target_states_pp_singleline_posctrl.c`

#### 关键代码位置
- `open_cache_ops()`：`77`
- `flush_icache_all()`：`83`
- `run_direct_batch()`：`301`
- `collect_spec()`：`390`
- `main()`：`438`
- 输出标题：`543`
- direct-oldline-same：`549`
- direct-oldline-ctrl：`553`
- spec-ret-oldline：`557`

#### 当前状态
- 这是一个更简化的对照版
- 本轮也做了 `rdtime + no-cache_ops` 补跑
- 但从“是否保留到新目录”的角度看，**优先级低于主文件和 `singleline_min`**

我的建议是：
- 如果后面要做代码迁移，**先保留主文件 + `singleline_min`**
- `singleline_posctrl` 作为辅助版本可后置整理

---

## 6. L1 frontend / D-cache 辅助实验

这两类不是本文重点，但如果你 review 时要判断“哪些值得迁走、哪些只是辅助脚手架”，可以参考：

### 6.1 `exp_icache_frontend.c`

#### 用途
不是严格意义上的 PP 主实验，而是：
- 看 frontend / I$ set pressure / predictor 压力是否会表现出来

#### 关键代码位置
- `measure_pattern()`：`98`
- `probe_skip_trap_arch_safety()`：`112`
- `main()`：`140`
- 输出 `pattern same/alt/thrash`：`166-168`

#### 建议
- 这个文件更像 **sanity-check / frontend microbenchmark**
- 迁移时可放到 `helpers/` 或 `microbench/`

---

### 6.2 `exp_dcache_evset.c`

#### 用途
- D-cache eviction set 构造
- 更偏向 Prime/Evict/Probe 风格辅助实验
- 目前还不是一份“已经整理完的最终 L1 D-cache PP 主程序”

#### 关键代码位置
- `open_cache_ops()`：`47`
- `main()`：`97`
- 参数 `flush_each_run`：`33`, `39-43`, `120`
- 打印 `cache_ops` 状态：`169-171`
- 每轮可能 flush：`180`, `183`

#### 建议
- 这份代码应该被归到 **evset / helper**，而不是最终 PP 主结果目录

---

## 7. 结果目录索引（目前最值得先 review 的）

### 7.1 L2
- `results/l2pp_real_hw_20260322/`
  - `SUMMARY_20260322.md`
- `results/l2pp_nocacheops_20260322/`
  - `SUMMARY_20260322.md`
- `results/l2pp_nocacheops_rdtime_20260322/`
  - `SUMMARY_20260322.md`
- `results/item17_rdtime_nocacheko_20260322/`
  - `SUMMARY.md`

### 7.2 L1
- `results/l1pp_rdtime_nocacheops_20260322/`
  - `SUMMARY.md`

### 7.3 更早的辅助结果
- `results/manual_20260304_evset/`
- `results/manual_20260304_icache_pure/`
- `results/method2_train_probe_20260305/`

这些可以保留，但在“迁到新目录”的优先级上应该低于前面的 L1/L2 主结果目录。

---

## 8. 代码 review 优先级建议

如果你准备先 review 再决定迁移，我建议按这个顺序看：

### 第一优先级：一定要先看
1. `src/timer_backend.c`
2. `src/exp_probe_capabilities.c`
3. `src/exp_l2_prime_probe.c`
4. `src/exp_icache_target_states_pp.c`
5. `src/exp_icache_target_states_pp_singleline_min.c`

### 第二优先级：辅助判断是否保留
6. `src/exp_icache_target_states_pp_singleline_posctrl.c`
7. `src/exp_icache_frontend.c`
8. `src/exp_dcache_evset.c`

### 第三优先级：后续再决定
9. `src/exp_icache_target_states_pp_fifo.c`
10. `src/exp_icache_target_states_pp_fifo_splitprobe.c`
11. `src/exp_icache_target_states_pp_witness.c`

---

## 9. 我对“后续迁移到新目录”的初步建议

如果这份文档内容你 review 后确认正确，我建议下一步把代码按下面思路拆：

### A. 核心公共层
- `timer_backend.c/.h`
- capability probe
- maybe：future `rdinstret` backend

### B. L2 Prime+Probe 主线
- `exp_l2_prime_probe.c`
- allocator / prep / result docs

### C. L1 I-cache Prime+Probe 主线
- `exp_icache_target_states_pp.c`
- `exp_icache_target_states_pp_singleline_min.c`
- （可选）`singleline_posctrl.c`

### D. helper / microbench
- `exp_icache_frontend.c`
- `exp_dcache_evset.c`
- 其他 witness / fifo / splitprobe 变体

这样迁完之后，主线和辅助线会清楚很多。

---

## 10. 目前最重要的、已经可以视为“结论稳定”的几点

1. **L2 PP 在这块板子上是成立的**。  
   包括：
   - THP
   - HugeTLB
   - `rdcycle`
   - `rdtime`
   - 有 `cache_ops`
   - 无 `cache_ops`

2. **L1 I-cache PP 在 `rdtime + 非 cache_ops` 下也成立**。  
   当前最清楚的证据是 `singleline_min` 和主程序 brief 版结果。

3. **当前 `rdcycle` backend 不需要额外 sudo 配置**，但它本质上依赖：
   - `perf_event_open + mmap + enable`
   - 当前系统是 `perf_event_paranoid=2`, `perf_user_access=1`

4. **`rdinstret` 也可以通过同样思路打开**，但这部分还没被正式整理进 repo。

---

## 11. 这份文档对应的本地路径

- `02_channels_and_primitives/REVIEW_SUMMARY_20260323.md`

如果你 review 后觉得这份总结正确，下一步我可以继续做两件事：

1. **按这份文档把主线代码迁到一个新目录并重命名**  
2. **顺手把 L1/L2/timer 的入口再做一轮瘦身和统一参数化**

