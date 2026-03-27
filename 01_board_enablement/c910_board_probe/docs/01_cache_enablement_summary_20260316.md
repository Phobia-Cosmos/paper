# C910 缓存使能与基础资料总结（2026-03-16）

这份文档是 `c910_board_probe/` 现在的**主入口**。  
目的不是重复所有细节，而是把当前仍然有用的缓存知识、关键代码、现状判断整理成一页。

---

## 1. 这个目录现在的定位

`c910_board_probe/` 现在只承担 3 件事：

1. 提供 `/dev/cache_ops` 这条板级缓存维护通道；
2. 说明 C910 的缓存结构、权限边界和基本事实；
3. 保存少量“仍值得保留”的基础验证代码。

它**不再**承担：

- 最新计时框架开发；
- predictor on/off A/B 基准；
- 主线 Spectre / Phantom 观测程序。

这些工作已经迁移到：

- `02_channels_and_primitives/`
- `03_train_victim_matrix/`
- `05_spectre_v1_validation/`
- `06_external_retests/`

---

## 2. 当前保留哪些代码，为什么

## 2.1 `cache_ops/` —— 最重要

这是当前整个项目里最有持续价值的板级基础设施。

作用：

- 通过 `/dev/cache_ops` 代理执行特权缓存维护指令；
- 给后续 I-cache / D-cache 实验提供：
  - `DCACHE.CIALL`
  - `DCACHE.CIVA`
  - `ICACHE.IALL`
  - `ICACHE.IVA`
  - 以及若干 PA/VA 版本操作

为什么保留：

- 后续所有 cache flush / invalidate 类实验都会依赖它；
- 这是当前项目和板子之间最关键的“实验接口层”。

相关文件：

- `../cache_ops/cache_ops.c`
- `../cache_ops/cache_ops.h`
- `../cache_ops/README.md`

---

## 2.2 `test_cache_ops_module.c`

作用：

- 直接把 `/dev/cache_ops` 的各类 ioctl 跑一遍；
- 确认哪些操作在当前板子上可用；
- 可快速定位“驱动是否加载 / 某条缓存维护指令是否挂住”。

为什么保留：

- 它是 cache_ops 模块的最直接回归测试。

---

## 2.3 `test_permission_fixed.c`

作用：

- 验证用户态到底能不能直接执行某些 T-Head 扩展缓存指令；
- 区分：
  - 可直接 U 态执行
  - 只能 S/M 态执行
  - 需要 `ucme` / 权限位配合

为什么保留：

- 这能直接回答“为什么某些 PoC 在用户态会 trap”。

---

## 2.4 `verify_encoding.s`

作用：

- 固定缓存指令编码；
- 在汇编/反汇编层面对照确认 `.word` 写法是否正确。

为什么保留：

- 当编译器/工具链对 T-Head 扩展支持不一致时，这个文件很实用。

---

## 2.5 `cache_test.c`

作用：

- 做较早期的 L1 D-cache 结构测试；
- 包含 hugepage、PIPT set 控制、L1D 计数器读法等内容。

为什么留着：

- 它对“PIPT + hugepage + set 控制”的解释仍有参考价值。

为什么不把它当主线程序：

- 后续更系统的 cache channel 与 IF 观测已经迁移到 Stage-02/03；
- 这里不再扩展它。

---

## 3. C910 缓存结构：当前最重要的事实

## 3.1 L1 I-Cache

- 64KB
- 2-way
- 64B line
- **VIPT**
- 512 sets

关键点：

- 用虚拟地址低位索引；
- 用物理地址做 tag；
- 和前端取指/预译码直接相关；
- 对 Phantom/IF 观测尤其重要。

---

## 3.2 L1 D-Cache

- 64KB
- 2-way
- 64B line
- **PIPT**
- 512 sets
- FIFO replacement

地址分解：

- offset: `PA[5:0]`
- index: `PA[14:6]`
- tag: `PA[63:15]`

关键含义：

- 用户态普通 4KB 页只能稳定控制页内的低位；
- 若想稳定构造同 set 地址，更适合使用大页或已知物理映射关系。

---

## 3.3 L2 Cache

- 1MB
- 16-way
- 64B line
- PIPT

在当前项目里：

- L2 更像背景层级；
- 主线侧信道与短窗口观测主要仍围绕 L1 I/D cache。

---

## 4. 和当前主线最相关的缓存结论

## 4.1 如果你只想证明“前端确实取到了目标代码”

优先用：

- **I-cache Flush+Reload**

不要先上：

- Prime+Probe
- D-cache load 泄露

原因：

- 当前板子上 I-cache 命中/失效率分离更稳定；
- 这足以证明 **transient fetch / IF 级痕迹**。

---

## 4.2 如果你想证明“执行到了 EX 并发出了 load”

那 I-cache 不够。

你还需要：

- D-cache side effect
- 或更强的 decode / execute 观测通道

当前我们的结论更偏向：

- IF：较容易看到
- EX：在 C910 上更难稳定看到

---

## 4.3 当前计时方式已经更新

历史上这里有很多代码默认假设：

- `rdcycle` 不可用
- 或只能用 `rdtime`

这个前提已经过时。

当前统一结论是：

> 用户态活跃实验统一应优先使用  
> `perf_event_open + mmap(perf user page) + rdcycle`

因此：

- 这里保留的基础代码若不直接参与主线实验，可不逐个改写；
- 真正还在继续跑的实验，应迁到共享 `timer_backend` 路径。

---

## 5. 对“是否要修改旧代码计时方式”的建议

## 5.1 要改的

如果某段代码满足：

1. 现在还在主线里反复使用；
2. 结果解释依赖细粒度 timing；
3. 它当前还在用 `rdtime` / 旧式 `perf read`

那么应该改。

典型位置：

- `02_channels_and_primitives/`
- `03_train_victim_matrix/`
- `05_spectre_v1_validation/`
- `06_external_retests/`

---

## 5.2 不必改的

如果某段代码满足：

1. 只是 enablement 历史记录；
2. 现在不再作为主线程序使用；
3. 改了也不会改变当前研究决策

那么更适合：

- **归档**
- 在 README 里标明“已过时”

而不是继续维护。

这也是这次整理的原则。

---

## 6. 建议你现在看什么

如果你想快速进入“当前仍有用”的缓存基础：

1. `../cache_ops/README.md`
2. `../test_cache_ops_module.c`
3. `../test_permission_fixed.c`
4. `c910_memory_subsystem.md`
5. `c910_cache_complete_reference.md`

如果你想看真正还在跑的观测实验：

1. `../../02_channels_and_primitives/`
2. `../../03_train_victim_matrix/`
3. `../../05_spectre_v1_validation/`

---

## 7. 本次整理结论

### 保留

- cache_ops 模块
- cache 指令权限/接口验证
- 缓存结构参考文档
- 少量可读的基础缓存代码

### 归档

- PMU/perf 摸底草稿
- RAS 深度草稿
- cache sidechannel 早期 scratch
- 大量已被新计时框架取代的旧资料

一句话：

> `c910_board_probe/` 现在是“板级缓存基础设施 + 缓存知识底稿”，  
> 不再是“所有早期实验都堆在一起”的目录。
