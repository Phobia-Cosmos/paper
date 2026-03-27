# 01. 2023SP 参考代码分析与当前板子首轮结果（2026-03-14）

## 1. 参考目录

开发板参考代码路径：

- `/home/debian/Desktop/Mine-security-riscv-main`

其中和 Spectre v1 最直接相关的两个目录是：

- `spectre-v1/`
- `spectre/`

---

## 2. `spectre-v1/` 的作用与当前问题

### 2.1 文件作用

- `spectre-v1/hist.c`
- `spectre-v1/README.md`

这个目录不是经典的“泄露字节” PoC，更像是一个 **Spectre-v1 风格的前端取指 / 代码缓存现象演示**。

它的 README 说明：

- 条件分支被 mistrain；
- 随后出现 speculative fetching of code；
- 最终通过执行时间直方图观测 target 是否更热。

### 2.2 当前板子上的直接运行结果

原版 `hist.c` 使用 `rdcycle()`。

当前板子上结果：

- **原版直接执行会触发 `Illegal instruction`**
- 根因不是 `victim()` 本身，而是 `rdcycle` 在当前用户态环境不可直接使用。

### 2.3 改成 `rdtime()` 后的结果

我把 `rdcycle()` 全部替换为 `rdtime()` 以后重新运行，程序可以跑通，但结果基本塌缩：

- `Arch. access: 54`
- 直方图主要集中在：
  - `0: Hit=1000 Miss=1000`
  - `198: Hit=960 Miss=0`
- 其余 bucket 基本为 0

这说明：

1. 代码已经能跑；
2. 但 `rdtime` 对这个实现来说**过于粗糙**；
3. 当前这个版本的 `spectre-v1/hist.c` 在本板子上**不能作为可靠证据**。

---

## 3. `spectre/` 的作用与当前问题

### 3.1 文件作用

- `spectre/spectre.c`
- `spectre/README.md`

这是参考仓库里真正的 **经典 Spectre v1 数据泄露 PoC**：

- 通过 `if (idx < buf_size)` 做边界检查；
- 训练后用 OOB index 触发瞬态读取；
- 再用 `probe_array[tmp << 11]` 做 Flush+Reload 风格的数据缓存信道；
- README 里说在 C910 上应当能泄露出字符串：
  - `Spectre on RISC-V hardware!`

### 3.2 当前板子上的原版运行结果

当前板子上原版可以直接运行，因为它已经使用 `rdtime()`。

但输出不是目标字符串，而是大量杂乱字符，例如：

- `0x1e`, `0x32`, `0x28`, `0x27`, `0x31`, ...
- 每个候选字节的 `hit-count` 基本都接近 150

这说明当前 `CACHE_HIT_THRESHOLD=120` 在本板子上已经失效：

- 对 `rdtime` 而言阈值太大；
- 几乎所有 probe 都会被算作“命中”；
- 所以每个字节都被打满分，结果自然失真。

### 3.3 阈值改成 1 tick 后的结果

我把阈值从 `120` 改成 `1` 以后重跑：

- 输出不再全部打满；
- 但仍然没有恢复出正确的秘密字符串；
- 只是在随机字符之间有了一些波动，例如：
  - `6 W m 6 m V 6 ...`

结论：

- 原始阈值确实不适配当前板子；
- 但单纯把阈值改小还不够。

---

## 4. 为什么经典数据泄露版本在当前板子上不稳定

我进一步做了几轮针对性验证，主要发现如下：

### 4.1 `rdtime` 分辨率太粗

对单次数据访问做 `rdtime` Flush+Reload 校准时：

- 命中大量是 `0 tick`
- 缺失也经常是 `0~1 tick`

这意味着：

- 单次 load 的 D-cache 命中/缺失差，常常不足以稳定跨过 `rdtime` 的离散粒度；
- 经典单点阈值法天然会失真。

### 4.2 当前 probe-array 存在强固有偏置

做了高尝试次数统计以后发现：

- 某些 probe 索引天然就更容易得到 `0 tick`；
- 这些偏置远大于真实 secret 对应行的弱增益；
- 即使用 control/attack 差分统计，secret 值也没有升到前列。

### 4.3 结论

所以当前板子上：

- **经典 D-cache 字节泄露版 Spectre v1 还没有稳定跑通**；
- 至少在只使用 `rdtime` 的前提下，当前参考实现不够鲁棒。

---

## 5. 新设计：先做 IF-side fixed-target Spectre v1 primitive

既然：

- `rdcycle` 不可直接用；
- D-cache 单点测量对 `rdtime` 不友好；
- 但我们之前在 C910 上的 **I-cache timing** 实验是可行的；

那么更稳妥的下一步就是：

> 先验证一个 **IF-side 的 Spectre v1 原语**。

这就是当前目录里实现的：

- `src/exp_spectre_v1_if_demo.c`

它的结构是：

- victim：`if (x < size) target();`
- control：不做 taken training，再执行 OOB victim
- attack：先用 in-bounds 把分支训练为 taken，再执行 OOB victim
- probe：测量 `target()` 的执行时间

如果 attack 比 control 更快，就说明：

- OOB victim 在边界检查尚未完成时，已经**瞬态取指 / 瞬态进入 target block**；
- 这就是当前板子上最现实、最可落地的 Spectre v1 首个确认点。

---

## 6. IF-side fixed-target 首轮板上结果

我先做了一个临时原型，结果如下：

### 6.1 版本 A：control = not-taken training，attack = taken training

结果：

- `ctrl_mean = 10.967`
- `atk_mean  = 10.517`
- `delta(ctrl-atk) = +0.450`
- `ctrl_p50 = 12`
- `atk_p50  = 11`

解释：

- attack 组略快；
- 说明 taken training 后，OOB victim 对 target block 有轻微的预热效果；
- 这是一个**弱正信号**。

### 6.2 版本 B：control = no training，attack = taken training

结果：

- `ctrl_mean = 30.988`
- `atk_mean  = 30.788`
- `delta(ctrl-atk) = +0.200`
- `ctrl_p50 = 31`
- `atk_p50  = 31`
- `ctrl_p90 = 36`
- `atk_p90  = 33`

解释：

- mean 仍然是轻微正向；
- p50 持平；
- p90 略有改善；
- 同样属于**弱正信号**，但还不够强。

---

## 7. 当前阶段结论

到目前为止：

1. `spectre-v1/hist.c`
   - 原版：因为 `rdcycle` 非法指令不能直接用；
   - 改 `rdtime` 后：程序能跑，但结果塌缩，不足以作为证据。

2. `spectre/spectre.c`
   - 程序能跑；
   - 但当前板子上经典字节泄露没有稳定恢复出秘密。

3. 新的 `exp_spectre_v1_if_demo.c`
   - 已经证明 **Spectre-v1 风格的固定目标 IF 原语** 在当前板子上能跑；
   - 但信号还偏弱，需要继续加强实验设计。

---

## 8. 建议的下一步

接下来优先做两件事：

### 8.1 把 IF-side demo 强化成更稳定的板级基线

可以继续调的参数包括：

- `target` 代码块长度
- `train_reps`
- `scenario_reps`
- control 设计（无训练 / not-taken 训练 / 交错负对照）
- `array1_size` 的放置位置与冲刷方式

目标是把当前的 `delta ~ 0.2~0.45` 提高到更清晰、可重复的正值。

### 8.2 再决定是否继续追经典数据字节泄露

如果后续还要追 `spectre/spectre.c` 这种经典字节泄露版，建议优先从下面两个方向改：

- 更稳健的 probe 统计方式（不要再用单点粗阈值）
- 更适合当前板子的观测通道（例如转成 IF/I-cache 或更强的 D-cache 放大方案）

