# 05 Train Ret

本目录只讨论：

- **训练源是 return**：`ret` / `jalr x0, x1, 0`
- victim 可以是 `nonbranch / direct / indirect / conditional / ret`

## 1. ret 训练组和其他组最不一样的地方

`ret` 训练不能只写一个裸 `ret`。真正有效的 return 训练必须配套：

- `call_site: jal ra, callee`
- `callee: ret`

原因：

- 真正参与的是 **RAS（return address stack）**；
- RAS 依赖的是 call/return 配对与返回地址栈状态；
- 单独一个裸 `ret` 不足以形成可信的 RAS baseline。

## 2. 哪些结构会被用到

| 结构 | 是否主用 | 说明 |
|---|---:|---|
| RAS | 是 | ret 训练组的主结构 |
| BTB/target | 次要 | 某些实现里 ret miss 时可能回退到 BTB，但不是第一解释 |
| BHT | 否 | ret 不涉及方向预测 |

所以 ret 训练组的第一原则是：

- **先做 RAS baseline**
- 不要一开始就把 ret 当 BTB 组来做

## 3. 每种 victim 怎么设计

### A. victim = ret
这是 ret 训练组的第一优先。

设计目标：
- 验证 RAS 是否工作
- 验证 return-site 是否能被稳定预测

关键控制量不是 source index，而是：
- call depth 是否匹配
- return-site 是否匹配
- RAS 栈状态是否匹配

也就是说，ret->ret baseline 首先是：

- `depth_match`
- `depth_mismatch`
- `return_site_match`
- `return_site_control_a`
- `return_site_control_b`

而不是先讲 `row9_conflict / idx10_conflict`。

### B. victim = conditional / direct / indirect / nonbranch
这都属于 **asymmetric ret training**。

可以做，但都不应作为第一优先。

原因：
- 一旦 ret 训练去影响非-ret victim，解释会混入：
  - RAS
  - BTB fallback
  - frontend type confusion
- 如果没有先做稳 ret->ret，就很难判断信号来自哪。

#### 如果后续要做
建议统一思路：
- 训练使用真实 call/ret 对
- 在 victim dead path 放 return-site witness
- 先用 IF/EX 看是否存在短暂错误跳转
- 只把 RAS 当主解释，BTB 只作为备选解释

## 4. 推荐观测通道

### ret -> ret baseline
- IF：probe return-site I-cache
- EX：return-site 单条 load

### ret -> 非 ret victim
- 先 IF/EX
- 不先做 ID

## 5. 推荐优先级

1. `ret -> ret` RAS baseline
2. `ret -> conditional-taken -> EX`
3. `ret -> direct / indirect / nonbranch`

## 6. 当前状态

- 当前目录还没有正式成型的 ret 专项程序
- 后续写代码时，应优先补 `ret -> ret` baseline

## 7. 命名建议

ret 训练组不要优先用：
- `row9_conflict`
- `idx10_conflict`

而应优先用：
- `return_site_control_a`
- `return_site_control_b`
- `depth_match`
- `depth_mismatch`
- `ras_match`
- `ras_mismatch`
