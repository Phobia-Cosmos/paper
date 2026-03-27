# IF matrix 结果字段到底表示什么（2026-03-17）

## 1. 这组 IF 实验到底在测什么

当前 `exp_full_train_victim_if_matrix` 做的是一个 **IF-side coarse screening**：

- 先反复执行 training source
- 再执行 victim source
- 最后对一个预先选定的 `probe_target` 做 I-cache timing probe

如果 `probe_target` 在 `training + victim` 之后变快，说明：

> 相比只执行 victim，attack 路径更容易让这个 `probe_target` 在前端/I-cache 里变热。

这和“它被 frontend fetch 过”是**一致的**，但在当前设计里还不是严格证明。

---

## 2. pretty / summary 里的核心字段

## `ctrl_mean`

control 平均耗时。

流程是：

- 不做 training
- prepare icache
- 执行 victim
- probe `probe_target`

## `atk_mean`

attack 平均耗时。

流程是：

- 重复做 training
- prepare icache
- 执行 victim
- probe `probe_target`

## `delta(c-a)`

定义：

```text
control_mean - attack_mean
```

因此：

- `delta > 0`：attack 更快，说明 `probe_target` 更热
- `delta < 0`：attack 更慢，说明没看到想要的 IF-side 加速

## `ratio(a/c)`

定义：

```text
attack_mean / control_mean
```

因此：

- `< 1`：attack 更快
- `> 1`：attack 更慢

## `pos / neg`

按 round 看 `delta` 的正负：

- `pos`：该轮 `delta > 0`
- `neg`：该轮 `delta < 0`

如果一个 case 是 `5/1`，表示 6 轮里 5 轮 attack 比 control 快。

## `delta median`

6 轮（或更多轮）round 结果的中位数，比 plain mean 更抗离群值。

## `trimmed mean`

裁掉最极端值后的平均数，用来减小单轮异常尖峰的影响。

---

## 3. “保留”到底是什么意思

这里的“保留”**不是**：

> 已经证明这个组合一定存在 Phantom，且 victim 一定触发了瞬态 fetch。

这里的“保留”实际含义是：

> 在当前这套较粗糙的 IF 筛选设计里，这个组合表现出相对稳定的正向 IF-side 差异，所以值得进入下一轮更严格验证。

也就是：

- 先不判死刑
- 先当候选
- 后续要用更强实验继续证伪/证实

---

## 4. 为什么现在还不能直接说“已经证明瞬态 fetch”

因为当前 full IF matrix 还有几个限制：

### 限制 1：probe 的是 training-side target，不是 paper-faithful 的 victim-derived `C'`

当前 direct-training 情况里，probe 还是 training 的 target。

所以正值可以解释为：

- training 残留影响还在
- victim 复用了相关预测状态
- 或 frontend 对 training-side 目标还有偏置

这和“victim mismatch 触发了一个干净的 Phantom fetch”不是同一个强度的结论。

### 限制 2：negative control 还不够强

当前 control 只是“不训练”。

更强的 negative control 应该是：

- 训练一个**同成本但不 alias** 的 source
- 这样才能更有力地说明差异来自 alias / prediction，而不是“有没有训练”本身

### 限制 3：IF timing 只能说明 probe 区域更热，不能单独区分来源

它可能来自：

- 真正的瞬态 fetch
- 前端预取/目标抓取
- training 残留
- 其他前端状态污染

所以 IF-only 本身更像 **候选发现通道**，不是最终定罪通道。

---

## 5. 那么当前结果能说明什么

以这次 `train_direct` 行为例：

### `train_direct__victim_direct`

- 这是参考对照
- 结果接近 0，正负轮次也接近对半

说明：

> 不是所有 `train_direct` 组合都会自然出现大正值。

### `train_direct__victim_indirect`

- mean delta 正
- median delta 正
- `5/1`

说明：

> 在当前 IF 粗筛下，这个组合比 direct->direct 更像是“attack 后 probe target 变热”的组合。

### `train_direct__victim_ret`

- 也呈现类似趋势

说明：

> 它也值得后续验证，但还不能直接当作已经成立的 Phantom。

---

## 6. 所以能不能说“确实被瞬态 fetch 了”？

**严格来说，现在还不能这么下结论。**

更准确的说法应该是：

> 当前结果与“该组合在 victim 阶段引发了额外的前端目标获取 / I-cache 热化”相一致；
> 这可能是瞬态 fetch，但还需要更严格的 case-specific 设计来确认。

如果你要把结论再拆细一点：

### 现在可以说

- 这个组合在 IF 侧 **表现出候选差异**
- attack 路径后 `probe_target` 更容易变快
- 因此它**值得保留为后续 Phantom 候选**

### 现在不能说

- 已经证明 victim 一定瞬态 fetch 了 training-side 目标
- 已经证明存在 decoder-detectable misprediction
- 已经证明这个组合可以直接用于攻击原语

---

## 7. 要把“候选”升级成“更像真的 IF-Phantom”需要什么

至少要做下面几件事：

1. **case-specific 布局**
   - direct / conditional 用 mirrored `C'`
   - 让 probe 变成 victim-derived target，而不是 training-side target

2. **matched negative control**
   - 训练一个不 alias 的 source
   - 比较 alias / non-alias

3. **继续用更强通道验证**
   - decode channel
   - 或 EX channel

只要这些更强实验也支持，才能把“保留候选”逐步升级成“更可信的 Phantom 证据”。
