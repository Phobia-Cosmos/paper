# 真实分支训练 baseline 总结（2026-03-24）

## 1. 这轮的目标

既然 `nonbranch` 训练不稳定，这一轮改成“真实会写预测结构的指令”做 baseline：

1. `indirect self-target IF`
2. `indirect self-target EX`
3. `BHT self baseline`
4. `cross-source indirect -> indirect EX`

重点是先验证：

- 真实 `jalr` 训练能否留下稳定 target-predict 痕迹；
- 真实 conditional training 能否留下稳定 direction-predict 痕迹；
- exact / row9 / control 这套 source-address 分组，在真实 indirect 训练下是否有稳定差异。

## 2. 新增程序

- `exp_indirect_self_if_baseline.c`
- `exp_indirect_self_ex_baseline.c`
- `exp_bht_self_baseline.c`
- `exp_indirect_alias_ex_baseline.c`

## 3. 关键结果

### 3.1 indirect self-target IF

主跑：
- NEG = 376
- TRAIN_T = 381
- TRAIN_C = 377
- POS = 205

强跑：
- NEG = 376
- TRAIN_T = 377
- TRAIN_C = 378
- POS = 204

结论：
- `POS` 明显更快，说明 IF probe 通道本身有效；
- 但 `TRAIN_C` 没有稳定优于 `TRAIN_T` 或 `NEG`；
- 因此 **没有得到稳定的 self-source indirect IF 证据**。

### 3.2 indirect self-target EX

主跑：
- NEG = 2918
- TRAIN_T = 2912
- TRAIN_C = 2887
- POS = 72
- `TRAIN_T - TRAIN_C = +25`

强跑：
- NEG = 2942
- TRAIN_T = 2945
- TRAIN_C = 2946
- POS = 71
- `TRAIN_T - TRAIN_C = -1`

结论：
- 主跑曾出现正信号；
- 但强参数复测后消失；
- 因此 **self-source indirect EX 结果不稳定，不能当成成立**。

### 3.3 BHT self baseline

主跑：
- TT cycles = 160, TN = 165, diff = +5
- mispredict diff = +1

强跑：
- TT cycles = 181, TN = 183, diff = +2
- mispredict diff = 0
- NT vs NN 也不稳定

结论：
- 目前只看到很弱的 cycle 摆动；
- raw `0x06` 没给出稳定放大；
- 因此 **BHT self baseline 目前也没有稳定证据**。

### 3.4 cross-source indirect -> indirect EX

布局：
- train_control source = `0x1483c`
- train_row9 source    = `0x1503c`
- train_exact source   = `0x1403c`
- victim source B      = `0x1603c`

符合：
- control：不同 idx10，不同 row9
- row9：同 row9，不同 idx10
- exact：同 idx10

主跑：
- NEG = 2940
- CONTROL = 2926
- ROW9 = 2880
- EXACT = 2873
- POS = 71
- `CONTROL - EXACT = +53`
- `ROW9 - EXACT = +7`
- `NEG - EXACT = +67`

强跑：
- NEG = 2902
- CONTROL = 2850
- ROW9 = 2879
- EXACT = 2876
- POS = 71
- `CONTROL - EXACT = -26`
- `ROW9 - EXACT = +3`
- `NEG - EXACT = +26`

结论：
- 主跑看起来像有 exact 信号；
- 但强跑后 `CONTROL` 反而更低，exact 优势消失；
- 因此 **cross-source indirect EX 也还不稳定**。

## 4. 当前最稳妥的判断

1. **把训练从 nonbranch 切到真实分支，是对的。**
2. 但在当前这几组 baseline 中：
   - indirect self IF：不成立
   - indirect self EX：不稳定
   - BHT self：不成立
   - indirect alias EX：不稳定
3. 目前还不能说“真实 indirect / conditional 训练已经稳定地产生了我们要的预测痕迹”。

## 5. 这说明什么

这说明下一步不能再继续做“宽而浅”的 baseline 了，而要进一步收窄：

### 更可能正确的方向

1. **只做 EX 通道**
   - 因为 IF 之前就一直偏弱；
   - D-cache reload 通道更强。

2. **只保留 cross-source 设计**
   - self-source 没有给出稳定结果；
   - 真正与攻击更相关的也是 source alias，不是 self-source。

3. **优先测 direct / indirect / ret 训练到 conditional-taken victim**
   - conditional victim 之前在 nonbranch EX 中是唯一稳定候选；
   - 现在应该把 training source 换成真实 branch，再看这个候选是否仍然存在。

## 6. 下一步建议

下一步最值得写的程序是：

- `direct -> conditional-taken -> EX`
- `indirect -> conditional-taken -> EX`
- `ret -> conditional-taken -> EX`

统一使用：
- `NEG / CONTROL / ROW9 / EXACT / POS`
- dead-path 单条 load witness
- `rdcycle` reload probe

也就是：

> 不再以 `indirect->indirect` 或 `self-BHT` 为主线，
> 转而围绕“conditional victim 的 EX 候选点”展开真实 branch training。
