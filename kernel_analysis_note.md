# RevyoS RISC-V 内核汇编分析起步记录

## 结论
- **不需要先把整个内核都“弄成汇编”再看。**
- 更合理的做法是：**先选入口点**（syscall / trap / ioctl / 文件操作 / 驱动回调），再只生成对应 `.s` 和 `.o`，按**符号级**查看汇编。
- 如果后面确实要做大范围审计，再额外生成 `vmlinux` 做全局索引。

## 我在本地已经做的事
源码目录：
- `/home/undefined/Desktop/os/src/revyos-linux-2a44b04d6`

输出目录：
- `/home/undefined/Desktop/paper/kernel-demo-out`

已生成：
- `arch/riscv/kernel/entry.s`
- `arch/riscv/kernel/traps.s`
- `kernel/sys.s`
- `arch/riscv/kernel/traps.o`
- `kernel/sys.o`

说明：
- 使用了 `ARCH=riscv`
- 使用了 `CROSS_COMPILE=riscv64-linux-gnu-`
- 因本机缺少 `libelf.h`，我关闭了 `CONFIG_DEBUG_INFO_BTF` 以便只生成需要的 `.s/.o`

## 建议工作流
1. 先选目标：例如 `getpid`、`openat`、某驱动 `ioctl`、某个内核函数。
2. 找入口：
   - 用户态 syscall：`ecall -> do_trap_ecall_u -> syscall_handler -> sys_call_table[n] -> __riscv_sys_xxx`
3. 只编译相关文件到 `.s` / `.o`
4. 看 `.s` 理解编译器展开结果
5. 看 `.o` 的 `objdump -dr --disassemble=<symbol>` 获取更精确的符号级反汇编
6. 需要更大范围时，再构建 `vmlinux`

## 这次演示的链路：getpid
- syscall 号：`__NR_getpid = 172`
- 源码定义：`kernel/sys.c` 中 `SYSCALL_DEFINE0(getpid)`
- RISC-V syscall 分发：
  - `arch/riscv/kernel/entry.S`
  - `arch/riscv/kernel/traps.c`
  - `arch/riscv/include/asm/syscall.h`
  - `arch/riscv/kernel/syscall_table.c`

### 关键观察
- `arch/riscv/kernel/entry.S` 的异常向量表把 `ecall from U-mode` 指到 `do_trap_ecall_u`
- `do_trap_ecall_u`：
  - 从 `regs->a7` 取 syscall 编号
  - `regs->epc += 4`
  - 保存 `orig_a0`
  - 缺省把返回值设为 `-ENOSYS`
  - 调 `syscall_enter_from_user_mode`
  - 编号合法时调 `syscall_handler`
- `syscall_handler`：
  - 取 `sys_call_table[syscall]`
  - 调用对应 `__riscv_sys_xxx`
  - 把返回值写回 `regs->a0`
- `__riscv_sys_getpid`：
  - 最终调用 `__task_pid_nr_ns(current, PIDTYPE_TGID, NULL)`

## 常用命令
```bash
# 生成配置
make -C /home/undefined/Desktop/os/src/revyos-linux-2a44b04d6 \
  O=/home/undefined/Desktop/paper/kernel-demo-out \
  ARCH=riscv revyos_defconfig

# 如遇 BTF/libelf 问题
/home/undefined/Desktop/os/src/revyos-linux-2a44b04d6/scripts/config \
  --file /home/undefined/Desktop/paper/kernel-demo-out/.config \
  -d DEBUG_INFO_BTF -d DEBUG_INFO_BTF_MODULES

make -C /home/undefined/Desktop/os/src/revyos-linux-2a44b04d6 \
  O=/home/undefined/Desktop/paper/kernel-demo-out \
  ARCH=riscv olddefconfig

# 只生成相关汇编
make -C /home/undefined/Desktop/os/src/revyos-linux-2a44b04d6 \
  O=/home/undefined/Desktop/paper/kernel-demo-out \
  ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- \
  arch/riscv/kernel/entry.s arch/riscv/kernel/traps.s kernel/sys.s

# 只生成相关目标文件
make -C /home/undefined/Desktop/os/src/revyos-linux-2a44b04d6 \
  O=/home/undefined/Desktop/paper/kernel-demo-out \
  ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- \
  arch/riscv/kernel/traps.o kernel/sys.o

# 看某个符号的反汇编
riscv64-linux-gnu-objdump -dr \
  --disassemble=do_trap_ecall_u \
  /home/undefined/Desktop/paper/kernel-demo-out/arch/riscv/kernel/traps.o

riscv64-linux-gnu-objdump -dr \
  --disassemble=__riscv_sys_getpid \
  /home/undefined/Desktop/paper/kernel-demo-out/kernel/sys.o
```

## 你下一步应该怎么做
- **不要先全内核漫无目的扫。**
- 先列一个目标清单：
  - 哪个 syscall / 哪个驱动 ioctl / 哪个内核函数是你后续验证的入口。
- 然后对每个目标做三件事：
  1. 找源码入口
  2. 生成该文件 `.s` 和 `.o`
  3. 只看相关符号的反汇编

如果后面你想要的是“把某一批目标函数统一导出汇编并整理成索引”，可以在这个基础上继续自动化。
