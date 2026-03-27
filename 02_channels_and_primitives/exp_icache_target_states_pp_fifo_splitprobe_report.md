# FIFO split-probe I-cache 实验记录

日期：2026-03-20  
开发板：`77-riscv`  
源码：`02_channels_and_primitives/src/exp_icache_target_states_pp_fifo_splitprobe.c`  
二进制：`/home/debian/paper/02_channels_and_primitives/bin/exp_icache_target_states_pp_fifo_splitprobe`

> 说明：本版本是**在保留当前 FIFO 版本不动**的前提下新增的 split-probe 版本。  
> 保留文件：
> - `src/exp_icache_target_states_pp.c`
> - `src/exp_icache_target_states_pp_witness.c`
> - `src/exp_icache_target_states_pp_fifo.c`
> - `src/exp_icache_target_states_pp_fifo_splitprobe.c`

---

## 1. 这版改了什么

上一版 `exp_icache_target_states_pp_fifo.c` 的问题是：

- 在**同一个 fresh round**里先 probe `young`，再 probe `old`；
- 第一次 probe 本身就可能影响第二次 probe；
- 因而 FIFO 下“到底是谁先被淘汰”会被 probe 自己扰乱。

所以这版 `split-probe` 的核心改动是：

- `young`、`old`、`pair` **分开采样**；
- 每个指标都在**独立 fresh campaign** 里测；
- 也就是：
  - `young` 有自己的一套 flush/prime/trigger/probe
  - `old` 有自己的一套 flush/prime/trigger/probe
  - `pair` 也单独跑

这样比上一版更适合看 FIFO 下的 old/young 差异。

---

## 2. 地址与角色表（采用 run2）

主记录命令：

```bash
ssh -o ConnectTimeout=8 debian@192.168.55.135 \
"cd /home/debian/paper/02_channels_and_primitives && \
 taskset -c 0 ./bin/exp_icache_target_states_pp_fifo_splitprobe 20 120 2048 64 \
 | tee /tmp/exp_icache_target_states_pp_fifo_splitprobe_run2.txt"
```

### 2.1 目标地址 / probe 地址

假设：

- I-cache line = 64B
- sets = 512
- 同 set span = `512 * 64 = 32768 = 32KB`
- modeled set index 近似取 `VA[14:6]`

| 符号 | 地址（run2） | 权限/状态 | set | off | 作用 |
|---|---:|---|---:|---:|---|
| `T_x` | `0x0000003fac0ba000` | mapped + X | 128 | 0 | 目标可执行指令行 |
| `T_nx` | `0x0000003fac0c2000` | mapped + NX | 128 | 0 | NX 对照 |
| `T_unmapped` | `0x0000003fac0ca000` | unmapped | 128 | 0 | unmapped 对照 |
| `conf[0]` | `0x0000003fac23a000` | RX | 128 | 0 | same-set prime/probe line 0 |
| `conf[1]` | `0x0000003fac242000` | RX | 128 | 0 | same-set prime/probe line 1 |
| `ctrl[0]` | `0x0000003fac23e000` | RX | 384 | 0 | different-set control line 0 |
| `ctrl[1]` | `0x0000003fac246000` | RX | 384 | 0 | different-set control line 1 |

### 2.2 训练 / victim 地址

| 符号 | 地址（run2） | set | off | low12 | 作用 |
|---|---:|---:|---:|---:|---|
| `A+` | `0x0000002aca26603c` | 384 | 60 | `0x03c` | 正训练源 |
| `A-` | `0x0000002aca26713c` | 452 | 60 | `0x13c` | 负训练源 |
| `B` | `0x0000002aca26803c` | 0 | 60 | `0x03c` | victim source |

结论：

- `A+` 与 `B` 的 `low12` 匹配；
- `A-` 与 `B` 的 `low12` 不匹配；
- `T_x/T_nx/T_unmapped/conf[0]/conf[1]` 处于同一个 modeled set。

---

## 3. FIFO 设计表

| 顺序 | prime 顺序 | old line | young line | probe 顺序 | 预期 |
|---|---|---|---|---|---|
| `O01` | `conf[0] -> conf[1]` | `conf[0]` | `conf[1]` | `young -> old` | 若 `T_x` 进入，优先影响 `conf[0]` |
| `O10` | `conf[1] -> conf[0]` | `conf[1]` | `conf[0]` | `young -> old` | 若 `T_x` 进入，优先影响 `conf[1]` |

split-probe 版本的关键点：

- `same-set young`
- `same-set old`
- `same-set pair`

这三个不是同一轮里一起测，而是**分三组独立实验**来测。

---

## 4. direct 结果摘要

### 4.1 run2 / O01

| 指标 | base mean | `T_x` mean | `T_x - base` |
|---|---:|---:|---:|
| same-set young | 276633.000 | 275061.450 | -1571.550 |
| same-set old | 271013.050 | 269175.900 | -1837.150 |
| same-set pair | 273359.050 | 275893.100 | +2534.050 |
| ctrl pair | 276152.950 | 274885.350 | -1267.600 |

解释：

- O01 没有给出很干净的 FIFO old-line 优先变慢图像；
- `pair` 有上升，但 `old` 并没有比 `young` 更强。

### 4.2 run2 / O10

| 指标 | base mean | `T_x` mean | `T_x - base` |
|---|---:|---:|---:|
| same-set young | 277156.500 | 271924.150 | -5232.350 |
| same-set old | 273386.700 | 274141.700 | +755.000 |
| same-set pair | 272120.750 | 279750.900 | +7630.150 |
| ctrl pair | 276695.800 | 281443.000 | +4747.200 |

解释：

- O10 比 O01 更像 FIFO 预期：
  - `young` 下降，`old` 上升；
  - `old-minus-young amplification = +5987.350`
- 但 `ctrl pair` 也明显上升，所以**同样存在系统噪声/共模干扰**。

### 4.3 direct 分类

两轮 run 都一致：

- `T_x`：可执行并正常返回
- `T_nx`：`SEGV_ACCERR`
- `T_unmapped`：`SEGV_MAPERR`

因此：

- 目标页状态构造是正确的；
- mapped+X / mapped+NX / unmapped 的 direct 分类成立。

---

## 5. speculative 结果摘要

### 5.1 run2 / O01

| 指标 | control | negative | positive | `pos - ctrl` |
|---|---:|---:|---:|---:|
| same-set young | 272070.767 | 274207.758 | 274150.983 | +2080.217 |
| same-set old | 273119.983 | 273230.333 | 273680.267 | +560.283 |
| same-set pair | 276082.325 | 274879.217 | 274151.808 | -1930.517 |
| ctrl pair | 276994.683 | 277960.883 | 278125.650 | +1130.967 |

解释：

- `positive` 在 same-set young 上有上升；
- 但 `same-set pair` 反而下降；
- 而且 `ctrl pair` 也上升。  
=> **不够干净。**

### 5.2 run2 / O10

| 指标 | control | negative | positive | `pos - ctrl` |
|---|---:|---:|---:|---:|
| same-set young | 271121.867 | 271802.642 | 271371.017 | +249.150 |
| same-set old | 272500.267 | 271658.758 | 271592.558 | -907.708 |
| same-set pair | 273014.800 | 274853.917 | 274416.642 | +1401.842 |
| ctrl pair | 276207.200 | 276421.725 | 275767.425 | -439.775 |

解释：

- `same-set pair` 有一定正向上升；
- `ctrl pair` 没有同步上升；
- 但 FIFO 角度看，`old` 并没有比 `young` 更慢，反而更低。  
=> **对“FIFO old-line 被 speculative fetch 淘汰”这一点，证据依旧不强。**

### 5.3 run1 补充观察

run1 命令：

```bash
ssh -o ConnectTimeout=8 debian@192.168.55.135 \
"cd /home/debian/paper/02_channels_and_primitives && \
 taskset -c 0 ./bin/exp_icache_target_states_pp_fifo_splitprobe 12 80 2048 32 \
 | tee /tmp/exp_icache_target_states_pp_fifo_splitprobe_run1.txt"
```

run1 中：

- direct `O10` 也出现了相对更像 FIFO 的方向：
  - `young` 下降较多；
  - `old` 略升；
  - `old-minus-young amplification = +4686.167`
- speculative 仍然不够稳定，没有形成清晰的 old-line flip 图像。

---

## 6. 与上一版 FIFO-aware 的比较

相对 `exp_icache_target_states_pp_fifo.c`，这版 split-probe：

### 改进点
- 避免了“同一轮先 probe young 再 probe old”带来的自干扰；
- direct `O10` 上，FIFO 方向性**看起来稍微更合理了一点**。

### 仍然存在的问题
- speculative 部分依然噪声较大；
- 没有稳定复现：
  - `O01` 时 old=`conf[0]` 变慢；
  - `O10` 时 old=`conf[1]` 变慢；
  这种理想的“flip”现象。

所以当前最准确的结论是：

> split-probe 版本**在方法上比上一版更合理**，但目前数据还不足以把 speculative FIFO 证据显著增强到“强证明”的程度。

---

## 7. 当前结论

### 可以确认的

1. split-probe 代码已经写好并在板上跑通。  
2. direct 下的三种页状态分类依旧成立。  
3. FIFO-aware 的 `O01/O10` 双顺序设计已经实现。  
4. split-probe 确实消除了 old/young 同轮 probe 的一个干扰源。  

### 不能过度声称的

目前还**不能**说：

- speculative fetch 已经被 split-probe 版本以“FIFO old-line 淘汰翻转”的方式严格证明。

更保守的说法应是：

> 这版 split-probe 是一个更合理的 FIFO 测量改进版；direct 上有一定方向性改善，但 speculative 上仍然偏噪声，需要继续优化。

---

## 8. 板上文件

- 源码：`/home/debian/paper/02_channels_and_primitives/src/exp_icache_target_states_pp_fifo_splitprobe.c`
- 二进制：`/home/debian/paper/02_channels_and_primitives/bin/exp_icache_target_states_pp_fifo_splitprobe`
- 日志：
  - `/tmp/exp_icache_target_states_pp_fifo_splitprobe_run1.txt`
  - `/tmp/exp_icache_target_states_pp_fifo_splitprobe_run2.txt`

---

## 9. 下一步建议

如果继续做，我建议优先顺序是：

1. **保留当前 split-probe 版本不动**；
2. 新建一个 `fifo_splitprobe_v2`：
   - 对每个指标输出 `median / trimmed mean`；
   - 增加 “positive > control 的样本比例”；
3. speculative 部分把 **pair 通道** 与 **single-line old/young 通道** 同时保留；
4. 如果要继续追 NX / unmapped，则要回到真正的 **BTB target injection** 设计，而不是当前这种“训练到 `T_x`”的路径。

