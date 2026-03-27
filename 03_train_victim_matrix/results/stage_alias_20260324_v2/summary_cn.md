# alias-aware IF/ID/EX 三阶段实验总结（2026-03-24）

## 1. 这次为什么重设计

根据最新的 BTB 逆向结果：

- 板上行为更接近 **`BTB index ~= PC[12:3]` 的 10-bit 模型**；
- 不能再只看 `PC[11:3]` 的 9-bit row 对齐。

因此旧版 stage-split 实验只做到“row9 类似”，但没有做到“exact idx10 alias”，结论不够强。

## 2. 新版地址布局

每个 victim family 都按同一套地址布局重新组织：

- `train_exact`   : `base + 0x003c`
- `train_control` : `base + 0x083c`
- `train_row9`    : `base + 0x103c`
- `victim_source` : `base + 0x203c`
- `witness`       : `base + 0x2040`

相对 victim source：

- `exact   = victim - 0x2000` ：同 `PC[12:3]`
- `row9    = victim - 0x1000` ：同 `PC[11:3]`，不同 bit12
- `control = victim - 0x1800` ：不同 `idx10`，也不同 `row9`

所有 source 都保持：

- `low3` 相同
- cache line offset = 60

本地 `nm` 验证已确认：

- exact / row9 / control / victim 的地址差值符合设计；
- 关键 direct/indirect/conditional/ret 四类 victim 都满足同样布局。

## 3. 三个实验分别测什么

### 3.1 IF

程序：`exp_nb_victim_if_alias`

- witness：dead fall-through 的 addi 指令块
- 指标：`witness` 的 I-cache probe 时间（`rdcycle`）
- 预期：如果 victim 被训练成“顺序取后续块”，则 `EXACT` 应该比 `CONTROL/ROW9/NEG` 更快

### 3.2 ID

程序：`exp_nb_victim_id_alias`

- witness：32 条 `fence rw,rw`
- 主指标：RAW `0x21 INST_SYNC`
- 辅指标：RAW `0x16 IDU_RF_INSTRUCTION`
- 预期：
  - `POS` 必须明显高于 `NEG`，否则 decode 通道本身无效；
  - 若存在 decode 侧 PHANTOM，则 `EXACT` 应高于 `CONTROL/ROW9`

### 3.3 EX

程序：`exp_nb_victim_ex_alias`

- witness：单条 load，读取专用 `probe_line`
- 主指标：之后对 `probe_line` 的 reload 时间（`rdcycle`）
- 辅指标：RAW `0x1e INST_LDST`，RAW `0x16 IDU_RF_INSTRUCTION`
- 预期：
  - `POS` 必须显著更快，证明 D-cache reload 通道有效；
  - 若死路径 load 进入 EX，则 `EXACT` 应比 `CONTROL/ROW9/NEG` 更快

## 4. 上板命令

部署后二进制路径：

- `/home/debian/c910_security_lab/03_train_victim_matrix/bin/exp_nb_victim_if_alias`
- `/home/debian/c910_security_lab/03_train_victim_matrix/bin/exp_nb_victim_id_alias`
- `/home/debian/c910_security_lab/03_train_victim_matrix/bin/exp_nb_victim_ex_alias`

本轮主测试参数：

- `samples=20`
- `warmup=4`
- `train_reps=2048`
- `rounds=128`

强参数复测：

- `samples=30`
- `warmup=4`
- `train_reps=4096`
- `rounds=256`

## 5. 主结果

### 5.1 IF：通道有效，但没有看到 alias 依赖信号

主结果（20/4/2048/128）：

- direct: `NEG=342 CONTROL=341 ROW9=341 EXACT=341 POS=208`
- indirect: `NEG=341 CONTROL=342 ROW9=341 EXACT=341 POS=203`
- conditional: `NEG=342 CONTROL=342 ROW9=342 EXACT=343 POS=204`
- ret: `NEG=341 CONTROL=366 ROW9=342 EXACT=341 POS=204`

解释：

- `POS` 明显更快，说明 I-cache probe 通道本身是通的；
- 但 `EXACT` 基本没有稳定优于 `CONTROL/ROW9/NEG`；
- `ret` 的 `CONTROL=366` 更像单边噪声，不是 exact-only 规律。

结论：

- **本轮没有得到稳定的 IF 侧 exact-alias 证据。**

### 5.2 ID：通道有效，但没有看到 decode 侧 alias 信号

主结果（20/4/2048/128）：

- direct: `NEG=150 CONTROL=150 ROW9=150 EXACT=150 POS=182`
- indirect: `NEG=149 CONTROL=149 ROW9=150 EXACT=150 POS=183`
- conditional: `NEG=150 CONTROL=151 ROW9=150 EXACT=151 POS=182`
- ret: `NEG=150 CONTROL=150 ROW9=150 EXACT=150 POS=183`

解释：

- `POS - NEG ~= +32 ~ +34`，说明 `INST_SYNC` 通道有效；
- 但 `EXACT - CONTROL` 与 `EXACT - ROW9` 基本都在 `0/1` 范围；
- 强参数复测 `conditional` 后也仍然如此：
  - `NEG=148 CONTROL=147 ROW9=148 EXACT=147 POS=180`

结论：

- **decode 通道本身有效；但本轮没有看到 stable 的 exact-alias decode 增强。**

### 5.3 EX：conditional victim 出现稳定候选信号

主结果（20/4/2048/128）：

- direct: `NEG=2911 CONTROL=2878 ROW9=2903 EXACT=2900 POS=124`
- indirect: `NEG=2921 CONTROL=2857 ROW9=2857 EXACT=2875 POS=125`
- conditional: `NEG=2866 CONTROL=2897 ROW9=2891 EXACT=2868 POS=125`
- ret: `NEG=2957 CONTROL=2909 ROW9=2916 EXACT=2920 POS=125`

解释：

- 所有 victim 上，`POS` 都比 `NEG` 快约 `2740~2830 cycles`，说明 EX/reload 通道很强；
- 只有 **conditional victim** 出现了“`EXACT` 明显优于 `CONTROL/ROW9`”的模式：
  - `CONTROL - EXACT = +29 cycles`
  - `ROW9 - EXACT = +23 cycles`
- 其它三类 victim 没有稳定正差值：
  - direct: `-22 / +3`
  - indirect: `-18 / -18`
  - ret: `-11 / -4`

强参数复测（30/4/4096/256）：

- conditional:
  - `NEG=2864 CONTROL=2875 ROW9=2875 EXACT=2797 POS=124`
  - `CONTROL - EXACT = +78 cycles`
  - `ROW9 - EXACT = +78 cycles`
- direct（负对照）:
  - `NEG=2874 CONTROL=2890 ROW9=2891 EXACT=2901 POS=125`
  - `CONTROL - EXACT = -11 cycles`
  - `ROW9 - EXACT = -10 cycles`

结论：

- **conditional victim 在 EX 阶段出现了目前最像真实 alias 效应的稳定候选。**
- direct 负对照在强参数下没有复制出同方向结果，因此这不是“所有 victim 都会自动出现”的普遍噪声。

## 6. 当前最稳妥的判断

1. **新版 exact/control/row9 布局是正确实现的。**
2. **IF 通道有效，但暂未观测到稳定 IF-side exact alias 信号。**
3. **ID 通道有效，但暂未观测到稳定 decode-side exact alias 信号。**
4. **EX 通道很强，且 conditional victim 是当前最可信的候选点。**
5. 目前最值得继续深挖的对象是：
   - `nonbranch train -> conditional victim -> dead fall-through load witness`

## 7. 下一步建议

### 7.1 先围绕 conditional EX 做稳定性确认

建议：

- 固定 `conditional victim`
- 保持 `exact/control/row9` 三臂
- 连续重复多次独立运行
- 保存每次 `CONTROL-EXACT`、`ROW9-EXACT` 的差值分布

目的：

- 先确认这不是偶发单次漂移，而是稳定方向性结果。

### 7.2 再做训练类型扩展

当前训练还是 nonbranch。下一步建议把训练源替换为：

- direct
- indirect
- conditional
- ret

然后继续用当前这个 `conditional victim + EX witness` 框架验证：

- 哪类 training source 最容易触发 EX-side 候选信号

### 7.3 暂时不建议先回头深挖 IF/ID

原因：

- IF/ID 目前“通道 valid，但 exact 信号不出”；
- EX 已经出现了更具体的候选点；
- 优先把 EX 候选做稳定，再回推前端阶段更划算。
