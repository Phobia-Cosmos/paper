# 02. 直接执行法验证 `unmapped` / `mapped but non-exec` / `mapped + exec`（2026-03-18）

## 目的

先验证我们讨论里的“情况 A”：

- 不依赖 BTB 训练；
- 直接把一个虚拟地址当成函数入口去执行；
- 用 Linux 的异常类型区分：
  - **未映射**：`SEGV_MAPERR`
  - **已映射但不可执行**：`SEGV_ACCERR`
  - **已映射且可执行**：正常返回

这只能证明“页面属性”本身，**不能**单独证明 Phantom P1 的“仅靠 transient fetch + I-cache 痕迹判断目标页属性”的微架构路径。

---

## 实验方法

程序：`../test_exec_mapping_permission.c`

对每个 case 都构造一页匿名页，并在页首写入一条最小 RISC-V stub：

- `ret == jalr x0, x1, 0 == 0x00008067`

然后分别测试：

1. **Unmapped**
   - `mmap(PROT_READ|PROT_WRITE)`
   - 写入 `ret`
   - `munmap`
   - 直接跳到原地址执行

2. **Mapped but non-executable**
   - `mmap(PROT_READ|PROT_WRITE)`
   - 写入 `ret`
   - `mprotect(PROT_READ)`
   - 直接跳到该地址执行

3. **Mapped and executable**
   - `mmap(PROT_READ|PROT_WRITE)`
   - 写入 `ret`
   - `mprotect(PROT_READ|PROT_EXEC)`
   - `__builtin___clear_cache(...)`
   - 直接跳到该地址执行

同时记录：

- `/proc/self/maps`：看该地址是否映射、权限是否含 `x`
- `mincore()`：看该页是否已经 resident / present
- `SIGSEGV` 的 `si_code`

---

## 开发板环境

在 `ssh lab-riscv` 上确认：

- 主机名：`revyos-meles`
- 内核：`Linux 6.6.119-th1520`
- 架构：`riscv64`
- 日期：**2026-03-18**

---

## 实测结果

### Case 1：未映射

- `maps`: 没有任何映射覆盖该地址
- `mincore`: `ENOMEM`
- 执行结果：`SIGSEGV`, `si_code=SEGV_MAPERR`

### Case 2：已映射但不可执行

- `maps`: `r--p`
- `mincore`: resident bit = 1
- 执行结果：`SIGSEGV`, `si_code=SEGV_ACCERR`

### Case 3：已映射且可执行

- `maps`: `r-xp`
- `mincore`: resident bit = 1
- 执行结果：正常返回

---

## 结论

在这块 `lab-riscv` 开发板上，**情况 A 已被直接程序验证**：

- **未映射**页：执行时触发 `SEGV_MAPERR`
- **已映射但不可执行**页：执行时触发 `SEGV_ACCERR`
- **已映射且可执行**页：可以正常取指并返回

因此，至少在 Linux 用户态可见行为上，`mapped` 和 `executable` 这两个属性可以被清楚区分。

下一步如果要更靠近论文 P1，需要把“直接跳转执行”升级成：

- **不发生架构性跳转**
- 只让前端因为 **BTB / 预测目标** 去 transiently fetch `T`
- 再用 **I-cache Prime+Probe** 检测 `T` 是否被 fetch

那时验证的才是论文里的 P1 oracle，而不只是页权限。
