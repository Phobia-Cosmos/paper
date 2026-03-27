# 2026-03-15：`Mine-security-riscv-main` 全量复测、Spectre 结果与 I-cache/rdcycle 分析

## 1. 本次复测做了什么

目标有三件事：

1. 把开发板上 `/home/debian/Desktop/Mine-security-riscv-main` 里的实验尽量全部复跑一遍；
2. 单独确认 `spectre/` 和 `spectre-v1/` 在当前板子上是否真的可复现；
3. 解释为什么我们自己的 `Spectre IF-side demo` 仍然不稳定，以及 `rdcycle` 下 I-cache 结果该怎么判定“是噪声还是信号”。

---

## 2. 复测环境与一个必要修正

当前板子上，用户态裸 `rdcycle/rdinstret` 不是天然可用的。  
要让它们在 U 态真正“走字”，需要：

- `perf_event_open(PERF_COUNT_HW_CPU_CYCLES)`
- `perf_event_open(PERF_COUNT_HW_INSTRUCTIONS)`
- `mmap(perf user page)`
- `ioctl(enable)`

因此我没有直接在原目录里裸跑，而是先在板子上复制了一份：

- 原始目录：`/home/debian/Desktop/Mine-security-riscv-main`
- 复测目录：`/home/debian/Mine-security-riscv-main-rerun`

然后做了两类修正：

1. 给 `rlibsc.h` 注入 `perf_counter_init.h`，在程序启动时自动启用 `cycles + instructions` perf 事件；
2. 把 `spectre/spectre.c` 的时间基准从 `rdtime` 改成 `rdcycle`。

对应脚本已保存：

- `06_external_retests/mine_security_riscv_20260315/scripts/setup_mine_rerun.sh`
- `06_external_retests/mine_security_riscv_20260315/scripts/run_mine_batch.sh`

---

## 3. 总体复测结论

## 3.1 最关键的结论

### A. `spectre/` 已经稳定跑通

`spectre/spectre.c` 在当前 C910 板子上，经过 `perf+mmap+rdcycle` 修正后，可以稳定泄露：

```text
Spectre on RISC-V hardware!
```

这说明：

> 当前板子上，经典 Spectre v1 风格的 D-cache 数据泄露 PoC 是可行的。

### B. `spectre-v1/` 的前端直方图也很清晰

`spectre-v1/hist.c` 复测后，命中峰主要在：

- `27 cycles`

而 miss 分布主要在：

- `72 cycles` 附近及以上

这说明：

> 前端/I-cache 侧的短暂取指痕迹，在这块板子上是能稳定测出来的。

### C. 我们自己的 `Spectre IF-side demo` 仍然不稳定

这个结论没有翻转。  
原因不是 `rdcycle` 本身失效，而是**实验结构设计本身太弱**，后面单独分析。

---

## 4. 各子目录复测结果总表

下面的“状态”分为：

- **成功**：编译+运行都完成，输出可解释
- **部分成功**：编译成功，但当前板子/当前输入下结果不强，或需要外部刺激
- **失败**：源码/Makefile 本身有问题
- **跳过**：依赖第二台机器、额外库、kernel module 等

| 目录 | 状态 | 结果摘要 |
|---|---|---|
| `access-retired` | 成功 | 需要手工 `prepare`。隐藏文件 `sec/foo` 的 retired count 明显高于其余猜测文件，实验成立。 |
| `aes_example` | 跳过 | 依赖旧版 OpenSSL 和额外库，不适合当前板上直接批量复测。 |
| `evict_reload_histogram` | 部分成功 | 能编译运行，但在 C910 上 hit/miss 几乎塌到同一主峰，信息价值有限。 |
| `fence-flush` | 部分成功 | 能运行，但它仍用 `rdtime`，两峰非常近，分辨率一般。 |
| `fgprime_probe_histogram` | 部分成功 | 能运行并出现多组峰，但 README 本来只宣称 C906；在 C910 上只能当参考，不能当严格结论。 |
| `flush-fault` | 失败 | 源码里残留 git merge conflict marker，直接无法编译。 |
| `flush_flush_histogram` | 成功 | 能看到主峰差异，说明 D-cache flush timing 仍然可测。 |
| `flush_reload_histogram` | 成功 | 分离很清楚，hit 在 `25 cycles`，miss 基本不落在低 bucket。 |
| `iflush_reload_histogram` | 成功 | 分离很清楚，I-cache hit 主峰在 `33 cycles`，miss 主峰在 `84 cycles` 左右。 |
| `inst-cycles` | 成功 | 跑通并输出“哪些指令不是常数时间”的清单。 |
| `interrupt-timing` | 部分成功 | 编译通过，但未注入外部 ping/中断流量，所以只拿到了超时基线。 |
| `m-mode-instr-count` | 跳过 | 需要 kernel module，当前这轮批量复测里先跳过。 |
| `mbedtls-key-leak` | 跳过 | 依赖第二台机器与离线后处理。 |
| `page-walk` | 部分成功 | 跑通，但当前 `rdtime` 粒度下 walk / no-walk 差异很弱。 |
| `prime_probe_histogram` | 失败/部分成功 | Makefile 自身会去构建有 bug 的 `hist-u74`；手工编译 `hist-c906` 后在 C910 上几乎完全塌陷，不适合作为当前板子的有效 Prime+Probe 基线。 |
| `spectre` | 成功 | 成功逐字泄露 `Spectre on RISC-V hardware!`。 |
| `spectre-v1` | 成功 | 前端命中/失效直方图很清楚，hit 主峰约 `27 cycles`。 |
| `square-multiply` | 成功 | Timing 与 retired instructions 都能区分两条路径。 |
| `timer-drift` | 部分成功 | 需要持续网络事件；这轮只拿到 baseline 超时。 |
| `timer-evaluation` | 成功 | `rdtime` 分辨率约 `1 tick ≈ 501ns`；手工复跑 `timer-resolution` 得到 `rdcycle` 增量约 2。 |
| `tlb_evict_histogram` | 部分成功 | 能运行，但当前 C910 上几乎塌到单峰，作为 TLB eviction 基线不够强。 |
| `zigzagger` | 成功 | 出现 3 个清晰 spike（约 bin 37/43/47），泄漏现象可见。 |

---

## 5. 重点结果摘录

## 5.1 `spectre/`：字符串恢复成功

日志：

- `06_external_retests/mine_security_riscv_20260315/raw/spectre.log`

核心输出：

```text
curr leak: Spectre on RISC-V hardware!
```

这说明：

- 当前 C910 板子并不是“完全没有 Spectre”；
- 只是不同实验结构对信号强弱的要求不同。

---

## 5.2 `spectre-v1/`：前端 I-cache 痕迹清楚

日志：

- `06_external_retests/mine_security_riscv_20260315/raw/spectre_v1.log`

核心特征：

- `Arch. access: 54`
- hit 主峰：`27 cycles`
- miss 主峰：`72 cycles` 附近

这说明：

> 当前板子对“错误训练导致的前端取指痕迹”是能抓到的。

---

## 5.3 `iflush_reload_histogram/`：I-cache Flush+Reload 基线清楚

日志：

- `06_external_retests/mine_security_riscv_20260315/raw/iflush_reload_histogram.log`

核心特征：

- hit 主峰约：`33 cycles`
- miss 主峰约：`84 cycles`

这个结果非常重要，因为它给了我们一个**I-cache 侧正控基线**：

> 如果只是想证明“某段代码被前端取到了 I-cache”，  
> 当前板子上用 I-cache Flush+Reload 是完全可行的。

---

## 5.4 `access-retired/`：隐藏文件探测成立

日志：

- `06_external_retests/mine_security_riscv_20260315/raw/access_retired_manual.log`

核心现象：

- 大多数猜测路径：retired count 约 `6933` 或 `7102`
- 真正存在但不可列目录项的 `sec/foo`：`7788`

说明：

> `rdinstret` 路径在正确 perf 初始化后也是有效的。

---

## 5.5 `timer-evaluation/`：当前板子时间基准

日志：

- `06_external_retests/mine_security_riscv_20260315/raw/timer_evaluation.log`
- `06_external_retests/mine_security_riscv_20260315/raw/timer_resolution_manual.log`

结果：

- `rdtime`: `1 tick ≈ 501ns`
- `rdcycle` 增量：约 `2`

这说明：

- `rdtime` 太粗，很多前端现象会被量化噪声淹掉；
- 只要用 `perf+mmap` 使能，`rdcycle` 才是当前板子上更可信的细粒度路径。

---

## 6. 为什么我们自己的 Spectre IF-side demo 不稳定

对应已有结果：

- `05_spectre_v1_validation/results/exp_spectre_v1_if_demo_rdcycle_lab_riscv_r5_20260314.txt`

它的 5 次 `delta(ctrl-atk)` 是：

- `+339.525`
- `-4.650`
- `+6.625`
- `-22.325`
- `-265.600`

而且：

- `ctrl_p50 = atk_p50 = 22400`
- `ctrl_p90 = atk_p90 = 22400`

### 我的判断

不是 `rdcycle` 不行，而是这个 demo 本身有 4 个结构问题：

### 1）探测点放得太深

我们的 victim 是：

- 条件分支
- 分支体里再去调用 `spectre_target()`

也就是说，CPU 不仅要：

1. 先把分支预测错
2. 还要进入分支体
3. 再走到 call
4. 再把 call target 取进来

这个链路比 `spectre-v1/hist.c` 的“直接测 victim 函数本身是否被带热”更深一层。

在 C910 上，这个额外深度很可能已经超过了可稳定利用的前端窗口。

### 2）probe block 太大

我们的 `spectre_target()` 故意做得比较长。  
但这带来一个副作用：

> 就算瞬态只把 target 的第一两个 I-cache line 取热了，  
> 后面剩下的 line 仍然会在架构 probe 时 miss，  
> 于是总体时间差被摊薄。

### 3）control 和 attack 最终都会架构性执行 probe

所以两者的差异不是“有/无执行”的差异，而只是：

> “probe 前 target 是否被额外预热了一点点”

这个差值本来就很小。

### 4）单个 sample 里聚合次数太大

当前实现里每个 sample 会累积多次 scenario。  
如果单次差异只有几 cycles，那么在累计后的总时间里容易被：

- 中断
- 调度
- 分支预测自身回热
- I-cache 其他行的 miss

全部冲淡。

### 结论

> 我们自己的 IF-side demo 失败，不是因为“板子上没有前端瞬态取指”；  
> 而更像是因为 **probe 点太深、probe 太大、统计口径太粗**。

这和 `spectre-v1/hist.c` 能跑通、`iflush_reload_histogram` 也能分峰，是一致的。

---

## 7. 用 rdcycle 做 I-cache Prime+Probe 风格测试：当前结果

为了回答“rdcycle 下 I-cache Prime+Probe 是否可用”，我另外跑了当前 Stage-02 里的纯 I-cache eviction 微基准：

- 板子目录：`/home/debian/paper_stage02_current`
- 程序：`./bin/exp_icache_evset_pure`

这个程序的思路是：

- `victim + conf_seq + probe_victim`
- 对照 `victim + ctrl_seq + probe_victim`
- 做差得到 `pure_delta_per_loop`

即一种**Prime+Probe 风格**的 I-cache 冲突测量。

### 7.1 单次 rdcycle 结果

单次样例：

```text
timer backend: rdcycle
...
n=0  pure_delta_per_loop =  0.195660
n=1  pure_delta_per_loop =  1.157600
n=2  pure_delta_per_loop =  1.612783
n=3  pure_delta_per_loop = -1.276097
n=4  pure_delta_per_loop = -0.258953
n=5  pure_delta_per_loop = -1.112400
```

### 7.2 重复 5 次（300k loops）

结果目录：

- `06_external_retests/icache_rdcycle_primeprobe_20260315/run*.log`

基线 `n=0`：

- mean = `0.063303 cycles/loop`
- std  = `0.296200`

可见：

- `n=4` 平均偏移约 `-1.037245`
- 但不同 run 间符号和幅度仍有波动

### 7.3 重复 5 次（1M loops）

结果目录：

- `06_external_retests/icache_rdcycle_primeprobe_20260315/loops1m/run*.log`

基线 `n=0`：

- mean = `0.105671 cycles/loop`
- std  = `0.247904`

一些点位出现更稳定的偏移：

- `n=4`: mean `-0.693327`，4/5 同号
- `n=5`: mean `-1.190104`，5/5 同号

但整体仍然比 I-cache Flush+Reload 更噪。

### 当前判断

> `rdcycle` 下 I-cache Prime+Probe 风格测试是能跑的，  
> 但在当前 C910 板子上，它**明显比 I-cache Flush+Reload 更噪声化**。

也就是说：

- 如果你的目标是“先确认前端痕迹存在”，优先用 **I-cache Flush+Reload**
- 如果你的目标是“进一步构造不共享代码的 Prime+Probe 通道”，那还需要更多重复、更多负对照和更稳的地址布局

---

## 8. 用 rdcycle 后，怎么判断结果是噪声还是信号

我建议按下面 4 条来判断，而不是只看单次均值。

## 8.1 先做正控

例如当前板子上：

- `flush_reload_histogram`: D-cache hit 主峰约 `25 cycles`
- `iflush_reload_histogram`: I-cache hit 主峰约 `33 cycles`，miss 主峰约 `84 cycles`

如果你的测量链路连这种正控都分不开，那么后面的瞬态实验一律不能信。

---

## 8.2 一定要有“空模型 / 负对照”

例如 I-cache Prime+Probe 风格测试里：

- `n=0`
- 或 `A-`（不别名）
- 或 control set

就是噪声基线。

这一步的目的，是得到：

> “什么情况下本来就会出现 ±X cycles 的摆动”

---

## 8.3 只在超过噪声带时才认为有信号

一个简单可执行的标准是：

### 经验标准

若某个 case 满足：

1. `|mean_shift| > 3 * std(null)`
2. 多次独立 run 至少 `80%` 同号
3. 中位数和均值方向一致

那我才会倾向于把它当成“可信信号”。

否则，只能叫：

> “有趋势，但还不能下结论”

---

## 8.4 看分布，不只看均值

如果出现下面这种情况：

- `p50`、`p90`、`p99` 基本不动
- 只有均值飘一点

那么很可能只是：

- 极少数 outlier
- 中断
- 调度
- 页故障/缓存偶然抖动

这正是我们自己的 IF-side demo 的问题之一：  
`p50/p90` 几乎完全重合，说明主分布没分开。

---

## 9. D-cache 泄露难时，能不能直接用 I-cache 证明瞬态执行

可以，但要区分你想证明的是哪一层。

## 9.1 如果你的问题是：

> “CPU 是否把某个预测目标真的取进了前端？”

那 **可以**。  
I-cache 命中本身就是有效证据。

这能证明：

- 至少发生了 **transient fetch / transient frontend activity**
- 对 Phantom 论文里的 **IF 阶段观测** 是足够的

---

## 9.2 但如果你的问题是：

> “那条路径上的指令是否真的执行到了 EX，并做了 load？”

那 **不够**。

因为 I-cache 只能证明：

- 代码被取了

不能单独证明：

- 代码执行到了 decode
- 更不能证明执行到了 execute / memory stage

---

## 9.3 当前对 C910 的更稳妥表述

结合现在的所有结果，我建议这样表述：

> 在 C910 上，I-cache 侧可以稳定证明**前端级瞬态取指**；  
> 但是否存在稳定、可利用的 **EX 级瞬态 load**，当前证据还不足。

这也是为什么：

- `spectre-v1/hist.c` 很清楚
- `iflush_reload_histogram` 很清楚
- 但 SLS dead-path load / 某些 D-cache 泄露实验并不强

---

## 10. 你自己复现时最重要的命令

## 10.1 先准备 patched rerun 目录

本地脚本：

- `06_external_retests/mine_security_riscv_20260315/scripts/setup_mine_rerun.sh`

板子上执行：

```bash
bash ~/setup_mine_rerun.sh
```

执行后会得到：

- `~/Mine-security-riscv-main-rerun`

---

## 10.2 经典 Spectre 字符串恢复

```bash
cd ~/Mine-security-riscv-main-rerun/spectre
make clean && make
./spectre
```

预期输出最终应包含：

```text
curr leak: Spectre on RISC-V hardware!
```

---

## 10.3 Spectre-v1 前端直方图

```bash
cd ~/Mine-security-riscv-main-rerun/spectre-v1
make clean && make
./hist
```

看点：

- hit 主峰约 `27 cycles`
- miss 主峰约 `72 cycles`

---

## 10.4 I-cache Flush+Reload 基线

```bash
cd ~/Mine-security-riscv-main-rerun/iflush_reload_histogram
make clean && make
./hist
```

看点：

- hit 主峰约 `33 cycles`
- miss 主峰约 `84 cycles`

---

## 10.5 D-cache Flush+Reload 基线

```bash
cd ~/Mine-security-riscv-main-rerun/flush_reload_histogram
make clean && make
./hist
```

看点：

- hit 主峰约 `25 cycles`

---

## 10.6 access-retired 隐藏文件探测

```bash
cd ~/Mine-security-riscv-main-rerun/access-retired
echo debian | sudo -S rm -rf sec
make
make prepare
./main
```

看点：

- `sec/foo` 的 retired count 应显著高于其它猜测文件。

---

## 10.7 rdcycle I-cache Prime+Probe 风格微基准

先把当前 Stage-02 源码同步到板子并编译（如果你尚未有 `~/paper_stage02_current`）：

```bash
cd ~/paper_stage02_current
make clean && make
```

单次运行：

```bash
./bin/exp_icache_evset_pure 300000 5 0
```

更稳一些的重复：

```bash
for i in 1 2 3 4 5; do
  ./bin/exp_icache_evset_pure 1000000 5 0
done
```

看点：

- 先看 `n=0` 的波动范围作为噪声带
- 再看 `n=4/5` 是否持续偏离 `n=0`

---

## 11. 原始结果文件

### Mine-security-riscv-main 复测日志

- `06_external_retests/mine_security_riscv_20260315/raw/*.log`

特别重要的几个：

- `spectre.log`
- `spectre_v1.log`
- `iflush_reload_histogram.log`
- `flush_reload_histogram.log`
- `access_retired_manual.log`
- `timer_resolution_manual.log`

### rdcycle I-cache Prime+Probe 风格重复结果

- `06_external_retests/icache_rdcycle_primeprobe_20260315/run*.log`
- `06_external_retests/icache_rdcycle_primeprobe_20260315/loops1m/run*.log`
- `06_external_retests/icache_rdcycle_primeprobe_20260315/summary.txt`
