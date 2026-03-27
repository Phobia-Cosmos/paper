# SV39 地址分布与开发板实测核对

日期：2026-03-22  
目标板：`lab-riscv` / `revyos-meles` / `Milk-V Meles` / `Linux 6.6.119-th1520`

## 1. 结论先行

基于 2026-03-22 对 `ssh lab-riscv` 的实测：

- 当前运行内核：`6.6.119-th1520`
- 启动方式：**非 UEFI**
- 内核支持 `EFI`/`EFI_STUB`，但**当前并不是通过 UEFI 启动**
- `CONFIG_RELOCATABLE`：关闭
- `CONFIG_RANDOMIZE_BASE`：关闭
- 因此当前板子：**未启用 RISC-V KASLR**
- 用户态 ASLR：**开启**
  - `/proc/sys/kernel/randomize_va_space = 2`
  - `/bin/bash`、`/usr/bin/ssh`、`/usr/bin/sudo` 都是 `DYN`（PIE）

这意味着：

- **内核地址布局**当前是固定/可预测的（至少不存在 KASLR 这层随机化）
- **用户态地址布局**仍然是随机化的

---

## 2. SV39 最重要的规则：不是看 bit47，而是看 bit38

在 RISC-V **SV39** 下：

- 虚拟地址是 64 位表示
- 但硬件只把其中 **39 位**当作有效虚拟地址位使用
- **bit38** 是 SV39 的“符号扩展位”
- **bits 63:39 必须全部等于 bit38**

也就是说，SV39 的 canonical address 规则是：

- 如果 `bit38 = 0`，那么 `bits63:39` 必须全 0
- 如果 `bit38 = 1`，那么 `bits63:39` 必须全 1

所以：

- **决定 SV39 地址是否合法的关键位是 `bit38`**
- `bit47` 只是一个观察高低半区时“顺带会看到”的高位，**不是 SV39 的签名位**

---

## 3. 为什么你会关心 bit47？——它在现象上仍然有参考意义

虽然 SV39 真正决定 canonicality 的是 `bit38`，但在你看到的地址表里：

- 用户态 canonical 低地址区域里，`bit47` 通常也是 `0`
- 内核态 canonical 高地址区域里，`bit47` 通常也是 `1`

所以 **bit47 可以帮助你快速肉眼分辨“这是偏低还是偏高的一侧”**，但不能单独用来判断地址是否合法。

### 3.1 示例表：bit47 不同、bit38 不同，会发生什么

| 示例地址 | 展开写法 | bit47 | bit38 | 是否 canonical | 说明 |
|---|---|---:|---:|---|---|
| `0x0000003fffffffff` | `0000_003f_ffff_ffff` | 0 | 0 | 是 | SV39 低 canonical 区间的最高地址 |
| `0x0000004000000000` | `0000_0040_0000_0000` | 0 | 1 | 否 | bit38=1，但高位没有全 1，落入 non-canonical hole |
| `0xffffffbfffffffff` | `ffff_ffbf_ffff_ffff` | 1 | 0 | 否 | bit38=0，但高位不是全 0，也落入 non-canonical hole |
| `0xffffffc000000000` | `ffff_ffc0_0000_0000` | 1 | 1 | 是 | SV39 高 canonical 区间的起点 |
| `0xffffffff80000000` | `ffff_ffff_8000_0000` | 1 | 1 | 是 | 典型的高地址内核虚拟地址 |

### 3.2 一句话理解

- `bit47=0` **不保证**地址合法
- `bit47=1` **也不保证**地址合法
- **只有当 `bits63:39` 正确符号扩展了 `bit38` 时，SV39 地址才 canonical**

---

## 4. SV39 官方地址分布表（展开版）

下面是你给出的 SV39 riscv64 地址布局，我按更适合阅读的形式重排，并补充了用途解释。

### 4.1 总体布局

| 区域 | 起始地址 | 展开起始地址 | 结束地址 | 展开结束地址 | 大小 | bit47 典型值 | 说明 |
|---|---|---|---|---|---:|---:|---|
| user-space virtual memory | `0x0000000000000000` | `0000_0000_0000_0000` | `0x0000003fffffffff` | `0000_003f_ffff_ffff` | 256 GB | 0 | 每个进程各自独立的用户态虚拟地址空间 |
| non-canonical hole | `0x0000004000000000` | `0000_0040_0000_0000` | `0xffffffbfffffffff` | `ffff_ffbf_ffff_ffff` | 约 16M TB | 0/1 都可能 | 不是合法 canonical 地址，CPU 不会把它当作正常 SV39 虚拟地址使用 |
| kernel-space virtual memory | `0xffffffc4fea00000` 起 | `ffff_ffc4_fea0_0000` 起 | `0xffffffffffffffff` 结束 | `ffff_ffff_ffff_ffff` | 高地址共享区 | 1 | 所有进程共享的内核空间 |

### 4.2 Kernel-space 细分区域

| 区域 | 起始地址 | 结束地址 | 大小 | 主要用途 | 对应场景 |
|---|---|---|---:|---|---|
| fixmap | `0xffffffc4fea00000` (`ffff_ffc4_fea0_0000`) | `0xffffffc4feffffff` (`ffff_ffc4_feff_ffff`) | 6 MB | 固定虚拟地址映射，给早期启动、特殊页、临时固定映射使用 | 早期页表、固定设备窗口、特殊调试/引导映射 |
| PCI io | `0xffffffc4ff000000` (`ffff_ffc4_ff00_0000`) | `0xffffffc4ffffffff` (`ffff_ffc4_ffff_ffff`) | 16 MB | PCI I/O 端口/窗口 | PCI/平台 I/O 访问 |
| vmemmap | `0xffffffc500000000` (`ffff_ffc5_0000_0000`) | `0xffffffc5ffffffff` (`ffff_ffc5_ffff_ffff`) | 4 GB | `struct page` 数组等元数据映射 | 物理页描述符元数据 |
| vmalloc / ioremap | `0xffffffc600000000` (`ffff_ffc6_0000_0000`) | `0xffffffd5ffffffff` (`ffff_ffd5_ffff_ffff`) | 64 GB | 动态内核虚拟映射区 | `vmalloc()`、模块临时映射、设备 MMIO 的 `ioremap()` |
| direct mapping of all physical memory | `0xffffffd600000000` (`ffff_ffd6_0000_0000`) | `0xfffffff5ffffffff` (`ffff_fff5_ffff_ffff`) | 128 GB | 物理内存的线性直映区（direct map / physmap） | 内核方便地访问 RAM；物理页到内核虚拟地址的线性映射 |
| kasan | `0xfffffff700000000` (`ffff_fff7_0000_0000`) | `0xfffffffeffffffff` (`ffff_fffe_ffff_ffff`) | 32 GB | KASAN shadow 区 | 地址越界/内存错误检测 |
| modules, BPF | `0xffffffff00000000` (`ffff_ffff_0000_0000`) | `0xffffffff7fffffff` (`ffff_ffff_7fff_ffff`) | 2 GB | 内核模块、BPF JIT 等放置区 | 可装载模块、JIT 代码 |
| kernel | `0xffffffff80000000` (`ffff_ffff_8000_0000`) | `0xffffffffffffffff` (`ffff_ffff_ffff_ffff`) | 2 GB | 内核映像本体（kernel image） | `_stext`、`.text`、`.data`、`.bss` 等 |

---

## 5. 各区域到底拿来做什么

### 5.1 user-space virtual memory

- 每个进程各自有一套
- 放：
  - 程序本体
  - 共享库
  - heap
  - stack
  - mmap 区
  - vdso/vvar
- 这里主要受 **用户态 ASLR** 影响

### 5.2 non-canonical hole

- 这块不是“可用但没映射”，而是 **地址格式本身不合法**
- 在 SV39 下，CPU 会要求地址满足 canonical 规则
- 不满足就不能作为正常虚拟地址使用

### 5.3 fixmap

- 少量固定用途的内核映射
- 特点是虚拟地址固定，不走普通动态分配
- 多用于早期启动或特殊硬件页

### 5.4 vmemmap

- 这里主要放“物理页描述符元数据”
- Linux 用 `struct page` 描述每个物理页
- `vmemmap` 就是这些描述符对象的虚拟映射区

### 5.5 vmalloc / ioremap

- 不是线性直映
- 是内核需要时动态申请的虚拟空间
- 常见用途：
  - `vmalloc()` 分配的大块虚拟内存
  - `ioremap()` 把设备寄存器映射进内核虚拟地址

### 5.6 direct map / physmap

这是你最关心的之一。

它的含义是：

- **整块物理内存 RAM 在线性地映射到一段内核虚拟地址空间中**
- 内核因此可以比较直接地访问普通物理页

注意：

- 这是**内核视角**的映射
- 不是用户态进程能直接访问的地址
- 也不等于“攻击者自动就能扫物理内存”

### 5.7 modules / BPF

- 可加载内核模块常放在这里
- BPF JIT 代码也常与这一区域有关
- 若启用 KASLR，这一带的基址也会更难预测

### 5.8 kernel

- 这是内核映像本体区
- `_stext`、`_etext`、`_sdata`、`_edata`、`_end` 等都在这里
- KASLR 的 kernel image 随机化，核心就是在“这一映像基址”上做随机偏移

---

## 6. 当前开发板的实测结果

### 6.1 当前运行环境

| 项目 | 实测结果 |
|---|---|
| 主机名 | `revyos-meles` |
| 板型 | `Milk-V Meles` |
| 当前运行内核 | `6.6.119-th1520` |
| 架构 | `riscv64` |
| CPU | `thead,c910` |
| 物理内存 | 约 `15.4 GiB` 可用（总物理地址窗口 16 GiB） |

### 6.2 启动方式与 KASLR 相关配置

| 项目 | 实测结果 | 结论 |
|---|---|---|
| `/sys/firmware/efi` | 不存在 | **非 UEFI 启动** |
| `/proc/cmdline` | 未见 `kaslr`/`nokaslr` 参数 | 当前未通过 cmdline 操控 KASLR |
| `CONFIG_RELOCATABLE` | `not set` | 不支持可重定位内核 |
| `CONFIG_RANDOMIZE_BASE` | `not set` | **KASLR 关闭** |
| `CONFIG_EFI` | `y` | 内核支持 EFI 能力 |
| `CONFIG_EFI_STUB` | `y` | 内核带 EFI stub |

### 6.3 当前引导链路

当前 `/boot/extlinux/extlinux.conf` 显示：

- `default l1`
- `l1 -> RevyOS GNU/Linux 6.6.119-th1520`

说明当前板子是：

- OpenSBI / U-Boot / extlinux 风格启动
- 运行的是 `6.6.119-th1520`
- 虽然内核编译了 `EFI_STUB`，但当前**不是 UEFI 模式启动**

### 6.4 当前 kernel image 链接地址（来自 `/boot/System.map-6.6.119-th1520`）

| 符号 | 地址 |
|---|---|
| `_stext` | `ffff_ffff_8000_2000` |
| `_text` | `ffff_ffff_8000_2000` |
| `_etext` | `ffff_ffff_80a5_0b4c` |
| `_sdata` | `ffff_ffff_80eb_0938` |
| `_edata` | `ffff_ffff_821a_6e00` |
| `_end` | `ffff_ffff_8222_a000` |

由于当前：

- `CONFIG_RELOCATABLE` 关闭
- `CONFIG_RANDOMIZE_BASE` 关闭

因此这组地址**很大概率也就是当前运行时的固定内核虚拟地址布局**。  
不过：

- 非 root 读取 `/proc/kallsyms` 时当前看到的是全 0
- 所以这里我们把 `/boot/System.map-*` 视为当前最可靠的“链接后符号地址参考”

### 6.5 用户态 ASLR 实测

| 项目 | 实测结果 | 结论 |
|---|---|---|
| `/proc/sys/kernel/randomize_va_space` | `2` | 用户态 ASLR 完整开启（含 heap） |
| `/bin/bash` | `DYN (PIE)` | 可执行基址可随机化 |
| `/usr/bin/ssh` | `DYN (PIE)` | 可执行基址可随机化 |
| `/usr/bin/sudo` | `DYN (PIE)` | 可执行基址可随机化 |
| `/proc/self/maps` | heap/libc/ld/vdso 地址呈高位随机分布 | 与用户态 ASLR 一致 |

结论：

- **内核 KASLR：关闭**
- **用户态 ASLR：开启**

---

## 7. 这块板上的物理内存分布（基于设备树）

### 7.1 主物理内存窗口

从 `/proc/device-tree/memory@0/reg` 解析得到：

| 项目 | 数值 |
|---|---|
| 物理起始地址 | `0x0000_0000_0020_0000` |
| 大小 | `0x0000_0003_ffe0_0000` |
| 物理结束地址 | `0x0000_0003_ffff_ffff` |

也就是：

- 主 RAM 从 **`0x0020_0000`** 开始
- 到 **`0x0000_0003_ffff_ffff`** 结束
- 总窗口大小约 **16 GiB - 2 MiB**

### 7.2 reserved-memory 节点

从设备树 `reserved-memory` 解析到的保留区如下：

| 节点 | 基址 | 大小 | 结束地址 | 用途/备注 |
|---|---|---:|---|---|
| `mmode_resv1@0` | `0x0000_0000` | `0x0004_0000` (256 KiB) | `0x0003_ffff` | M-mode 早期保留 |
| `mmode_resv0@40000` | `0x0004_0000` | `0x0002_0000` (128 KiB) | `0x0005_ffff` | M-mode 保留 |
| `framebuffer@10000000` | `0x1000_0000` | `0x0670_0000` (~103 MiB) | `0x166f_ffff` | framebuffer |
| `memory@1E000000` | `0x1e00_0000` | `0x0001_0000` (64 KiB) | `0x1e00_ffff` | 小块保留区 |
| `memory@20000000` | `0x2000_0000` | 组合区，共 `0x0040_0000` (4 MiB) | `0x203f_ffff` | 保留/设备用途 |
| `memory@20400000` | `0x2040_0000` | 组合区，共 `0x0040_0000` (4 MiB) | `0x207f_ffff` | 保留/设备用途 |
| `memory@32000000` | `0x3200_0000` | `0x00e0_0000` (14 MiB) | `0x32df_ffff` | 保留区 |
| `memory@32E00000` | `0x32e0_0000` | `0x0060_0000` (6 MiB) | `0x333f_ffff` | 保留区 |
| `memory@33400000` | `0x3340_0000` | `0x0020_0000` (2 MiB) | `0x335f_ffff` | 保留区 |
| `memory@33600000` | `0x3360_0000` | `0x0020_0000` (2 MiB) | `0x337f_ffff` | 保留区 |
| `memory@38400000` | `0x3840_0000` | `0x01e0_0000` (30 MiB) | `0x39ff_ffff` | 保留区 |

> 注：非 root 读取 `/proc/iomem` 时地址被内核隐藏成 `00000000-00000000`，因此这里以设备树 `memory@` / `reserved-memory` 为准做实测整理。

---

## 8. physical load address、虚拟地址随机化、物理地址随机化分别是什么

### 8.1 physical load address

指的是：

> **内核镜像被 bootloader/firmware 放进 DRAM 的物理地址**

这不是内核启用 MMU 后使用的虚拟地址。

### 8.2 普通 ASLR

普通 ASLR 主要影响：

- 用户进程的可执行文件基址（PIE）
- 共享库加载位置
- heap
- stack
- mmap 区
- vdso / vvar

它主要是：

- **用户态虚拟地址随机化**

### 8.3 KASLR

KASLR 主要影响：

- 内核映像虚拟基址
- 模块/BPF 等内核侧地址布局

它主要是：

- **内核虚拟地址随机化**

### 8.4 物理地址随机化

在某些启动路径（尤其 EFI stub 场景）下：

- kernel Image 的物理放置位置也可能被调整或重定位

但这不是你这块板当前的主路径。  
当前实测是：

- **非 UEFI 启动**
- **KASLR 关闭**

所以对你这块板当前运行状态来说，更关键的是：

- **内核虚拟地址固定**
- **用户态虚拟地址随机化开启**

---

## 9. 为什么要做 kernel image 随机化？

因为很多内核利用都依赖：

- 知道内核代码基址
- 知道 gadget 在哪
- 知道函数/静态对象/模块大概在哪

如果 kernel image 不随机：

- 这些地址跨重启更稳定
- 利用更容易复现
- 调试 exploit 更容易

所以 KASLR 的目的不是“绝对防住漏洞”，而是：

- 提高利用门槛
- 逼攻击者先解决地址信息问题
- 降低固定地址依赖型攻击的成功率

---

## 10. 你这块板当前应如何理解风险

截至 2026-03-22 的实测：

- **内核 KASLR：关闭**
- **用户态 ASLR：开启**
- **启动方式：非 UEFI**
- **当前运行内核：6.6.119-th1520**

因此：

- 内核地址布局当前是可预测/固定的
- 但用户态程序不是“全部固定”，因为用户态 ASLR 仍在工作
- 如果后续你要研究 kernel image、module、physmap、direct map、ROP 稳定性，这块板当前非常适合作为“无 KASLR 对照组”

---

## 11. 这次实测用到的关键命令

```bash
ssh lab-riscv 'uname -a'
ssh lab-riscv 'cat /proc/cmdline'
ssh lab-riscv 'test -d /sys/firmware/efi && echo EFI=yes || echo EFI=no'
ssh lab-riscv 'grep -E "^CONFIG_(RELOCATABLE|RANDOMIZE_BASE|EFI|EFI_STUB)=" /boot/config-$(uname -r)'
ssh lab-riscv 'cat /proc/sys/kernel/randomize_va_space'
ssh lab-riscv 'readelf -h /bin/bash /usr/bin/ssh /usr/bin/sudo'
ssh lab-riscv 'grep -E " (_stext|_etext|_sdata|_edata|_end)$" /boot/System.map-$(uname -r)'
ssh lab-riscv 'sed -n "1,200p" /boot/extlinux/extlinux.conf'
ssh lab-riscv 'python3 - <<PY ... 读取 /proc/device-tree/memory@0/reg ... PY'
ssh lab-riscv 'python3 - <<PY ... 读取 /proc/device-tree/reserved-memory ... PY'
```

---

## 12. 参考资料

- RISC-V Linux 虚拟内存布局：<https://docs.kernel.org/arch/riscv/vm-layout.html>
- RISC-V Linux 启动要求：<https://docs.kernel.org/arch/riscv/boot.html>
- Linux kernel self-protection（KASLR 总体说明）：<https://docs.kernel.org/security/self-protection.html>
- `randomize_va_space`：<https://docs.kernel.org/admin-guide/sysctl/kernel.html>

---

## 13. 你贴的 SV39 布局表，与这块板当前 vendor headers 的差异

你贴的表与上游 `docs.kernel.org/arch/riscv/vm-layout.html` 基本一致，适合作为**概念图**。  
但这块板当前安装的 **vendor kernel headers** 给出的常量，和那张上游文档表并不完全相同。

我在板子上直接确认到：

- `PAGE_OFFSET_L3 = 0xffffffd800000000`
  - 文件：`/usr/src/linux-headers-6.6-th1520/arch/riscv/include/asm/page.h`
- `VMALLOC_START = PAGE_OFFSET - VMALLOC_SIZE`
- `VMEMMAP_START = VMALLOC_START - VMEMMAP_SIZE`
- `PCI_IO_START = PCI_IO_END - PCI_IO_SIZE`
- `FIXADDR_START = FIXADDR_TOP - FIXADDR_SIZE`
  - 文件：`/usr/src/linux-headers-6.6-th1520/arch/riscv/include/asm/pgtable.h`

这意味着：

- **上游公开文档**：可以拿来理解 RISC-V / SV39 的总体设计
- **你这块板当前实际要以哪个布局为准**：应优先以 **本机正在使用的 headers + `/boot/System.map-*` + `/proc/device-tree`** 为准

### 13.1 这块板当前 headers 推导出的 SV39 内核虚拟布局（优先参考）

下面这个表是按这块板当前 `6.6.119-th1520` 安装头文件直接推导出来的。

| 区域 | 起始地址 | 结束地址 | 大小 | 说明 |
|---|---|---|---:|---|
| user-space | `0x0000000000000000` | `0x0000003fffffffff` | 256 GiB | 每个进程各自独立的用户态虚拟地址空间 |
| non-canonical hole | `0x0000004000000000` | `0xffffffbfffffffff` | 巨大空洞 | 不满足 SV39 canonical 规则 |
| fixmap | `0xffffffc6fea00000` | `0xffffffc6feffffff` | 6 MiB | 固定用途映射 |
| PCI I/O | `0xffffffc6ff000000` | `0xffffffc6ffffffff` | 16 MiB | PCI I/O window |
| vmemmap | `0xffffffc700000000` | `0xffffffc7ffffffff` | 4 GiB | `struct page` 等页元数据 |
| vmalloc / ioremap | `0xffffffc800000000` | `0xffffffd7ffffffff` | 64 GiB | 动态内核虚拟映射区 |
| direct map 容量窗口 | `0xffffffd800000000` | `0xfffffff7ffffffff` | 128 GiB | 物理内存线性直映窗口 |
| modules / BPF | 运行时靠近 `kernel` 下方 | 到 `0xffffffff80000000` 前 | 近 2 GiB 级别 | 模块和 BPF JIT 区 |
| kernel image | `0xffffffff80000000` 起 | 高地址顶部附近 | 2 GiB 顶部窗口 | 内核镜像链接区 |

### 13.2 这块板实际已安装 RAM 在 direct map 中占用哪一段

板子设备树给出的主 RAM：

- 物理起始：`0x0000000000200000`
- 物理结束：`0x00000003ffffffff`
- 大小：`0x00000003ffe00000`（约 `16 GiB - 2 MiB`）

因此这块板当前 **实际用到** 的 direct map 子区间大致是：

| 项目 | 数值 |
|---|---|
| direct map 虚拟起点 | `0xffffffd800000000` |
| direct map 虚拟终点（按当前 RAM 计算） | `0xffffffdbffdfffff` |
| `va_pa_offset = PAGE_OFFSET - phys_ram_base` | `0xffffffd7ffe00000` |

一句话：

> 这块板的 direct map **容量窗口**是 128 GiB，但当前实际安装 RAM 只占用了其中前面约 16 GiB 那一段。

---

## 14. SV39 页表拆解：PGD、PGD 项复制、`TASK_SIZE=0x4000000000` 到底是什么意思

### 14.1 SV39 地址如何拆

在 SV39 下，64 位虚拟地址会被按下面方式使用：

| 位段 | 含义 | 说明 |
|---|---|---|
| `63:39` | sign extension | 必须等于 `bit38` |
| `38:30` | VPN[2] | 顶层索引 |
| `29:21` | VPN[1] | 中间层索引 |
| `20:12` | VPN[0] | 末级索引 |
| `11:0` | page offset | 页内偏移 |

这块板头文件里也能对应上：

- `PAGE_SHIFT = 12`
- `PMD_SHIFT = 21`
- `PGDIR_SHIFT_L3 = 30`
- `VA_BITS_SV39 = 39`

文件位置：

- `arch/riscv/include/asm/page.h`
- `arch/riscv/include/asm/pgtable-64.h`
- `arch/riscv/include/asm/pgtable.h`

### 14.2 PGD 是什么

`PGD` = **Page Global Directory**，Linux 对“顶层页表页”的命名。

在这块板的 SV39 + 4 KiB 页大小下：

- `PAGE_SIZE = 4096`
- 一个页表项 8 字节
- 所以 `PTRS_PER_PGD = 4096 / 8 = 512`
- `PGDIR_SIZE = 1 << 30 = 1 GiB`

因此：

> **每一个 PGD 项覆盖 1 GiB 虚拟地址范围**。

### 14.3 `TASK_SIZE = 0x4000000000` 是什么意思

这在板子头文件里直接写了：

- `TASK_SIZE_64 = 0x4000000000`
- 也就是 **256 GiB**

它表示：

> RV64 + SV39 下，Linux 给用户态的可用虚拟地址上界是 256 GiB。

换算一下：

- `TASK_SIZE = 256 GiB`
- `PGDIR_SIZE = 1 GiB`
- 所以 `USER_PTRS_PER_PGD = TASK_SIZE / PGDIR_SIZE = 256`

也就是说：

| PGD 索引范围 | 含义 |
|---|---|
| `0 .. 255` | 用户态低半区 |
| `256 .. 511` | 内核态高半区 |

### 14.4 `sync_kernel_mappings()` 做了什么

板子头文件里的代码是：

- 文件：`/usr/src/linux-headers-6.6-th1520/arch/riscv/include/asm/pgalloc.h`
- 逻辑：在 `pgd_alloc()` 新建进程页表时，
  - 先把用户半区清零
  - 再调用 `sync_kernel_mappings(pgd)`
  - 把 `init_mm.pgd` 里**内核半区**的 PGD 项复制进去

可以直接概括成：

> **每个用户进程自己的页表，低半区是自己的；高半区的内核映射顶层项，是从内核主页表复制过来的。**

### 14.5 “用户态页表里会复制 kernel half 的 PGD 项”怎么理解

这句话不是说：

- 用户态可以直接读写内核内存

而是说：

- 该进程使用的那套页表里，**高半区顶层目录项也存在**
- 当 CPU 进入内核态时，不需要重建整套高半区映射
- 这些映射仍然受权限位约束，用户态不能因为“条目存在”就自动访问成功

### 14.6 为什么它会被安全人员重点关注

因为它意味着：

- 用户页表和内核页表不是完全隔离的
- 高半区映射结构在进程页表里是共享/继承的
- 一旦系统再叠加别的漏洞（例如地址泄漏、权限检查错误、硬件侧信道等），攻击面会比“彻底隔离页表”的设计更大

但必须强调：

> `sync_kernel_mappings()` **本身不是漏洞**。它是传统共享内核映射设计的一部分。真正的风险在于它和别的缺陷叠加后的效果。

---

## 15. `mmap` 随机化位数、PIE、普通 ASLR：这块板上现在是什么状态

### 15.1 `mmap_rnd_bits` 是什么

官方文档定义：

> 它用来控制 `mmap` 生成的 VMA 基址随机偏移使用多少 bit。

对这块板当前内核配置，我确认到：

| 项目 | 当前值 |
|---|---|
| `CONFIG_ARCH_MMAP_RND_BITS_MIN` | `18` |
| `CONFIG_ARCH_MMAP_RND_BITS` | `18` |
| `CONFIG_ARCH_MMAP_RND_BITS_MAX` | `24` |
| `CONFIG_ARCH_MMAP_RND_COMPAT_BITS_MIN` | `8` |
| `CONFIG_ARCH_MMAP_RND_COMPAT_BITS` | `8` |
| `CONFIG_ARCH_MMAP_RND_COMPAT_BITS_MAX` | `17` |

这表示：

- 这块板的 64 位 `mmap` 随机化默认编译值是 **18 bits**
- 架构允许的上限是 **24 bits**
- 32 位兼容进程对应的是 compat 那组值

运行时这两个 sysctl 文件在这块板上对普通用户是 **Permission denied**，所以：

- 我当前能确认的是**编译默认值**和**允许范围**
- 运行时精确值若要最终确认，最好用 root 再读一次 `/proc/sys/vm/mmap_rnd_bits`

### 15.2 `randomize_va_space` 和 PIE 的关系

这块板实测：

- `/proc/sys/kernel/randomize_va_space = 2`
- `/bin/bash` / `/usr/bin/ssh` / `/usr/bin/sudo` 都是 `DYN`（PIE）

含义分别是：

| 项目 | 作用 |
|---|---|
| `randomize_va_space=2` | 开启用户态 ASLR，包括 `mmap`、stack、VDSO、heap 等 |
| PIE | 让主程序本体也能像共享库一样在运行时改变装载基址 |

### 15.3 “可以直接关闭整个系统的 PIE 吗？”

严格说：**不能靠一个运行时开关把“所有现有 ELF 都变成非 PIE”**。

要区分两件事：

| 概念 | 本质 |
|---|---|
| PIE | 可执行文件的**编译/链接属性** |
| ASLR | 运行时是否对地址做随机化 |

所以：

- 你可以关闭 **ASLR**，让 PIE 二进制不再随机化装载地址
- 但这并不会把它们从 `ET_DYN` 变回 `ET_EXEC`
- 如果真想“整个系统没有 PIE”，那通常是**重建用户态软件栈/发行版 hardening 策略**，而不是改一个 sysctl

---

## 16. 这块板当前“安全 / 调试 / 可观测性”相关项总表

下面这张表是把你这次问到的关键项按“当前板子状态 + 用途 + 影响”整理出来。

| 项目 | 当前板子状态 | 它是干什么的 | 普通用户能否直接用 | 安全含义 |
|---|---|---|---|---|
| 内核 KASLR | **关闭** | 随机化内核镜像基址 | 否 | 内核地址更稳定、可预测 |
| 用户态 ASLR | **开启** (`randomize_va_space=2`) | 随机化用户进程地址布局 | 是 | 增加用户态利用难度 |
| PIE | `/bin/bash`、`ssh`、`sudo` 都是 PIE | 让主程序基址也可随机化 | 是 | 与 ASLR 配合 |
| `mmap_rnd_bits` | 默认 `18`，最大 `24` | 控制 `mmap` 随机偏移 bit 数 | 当前普通用户读取受限 | bit 越多，`mmap` 基址越难预测 |
| `CONFIG_STRICT_KERNEL_RWX` | `y` | 内核代码/数据严格 RWX 分离 | 否 | 减少可写可执行页面 |
| `CONFIG_STRICT_MODULE_RWX` | `y` | 模块区域也做严格 RWX | 否 | 降低模块代码面风险 |
| `CONFIG_HARDENED_USERCOPY` | `y` | 强化 usercopy 边界检查 | 否 | 降低错误复制导致的风险 |
| `CONFIG_FORTIFY_SOURCE` | `y` | 编译期/运行期强化部分内存操作 | 否 | 增强基础防护 |
| `CONFIG_STACKPROTECTOR_STRONG` | `y` | 栈保护 cookie | 否 | 降低部分栈溢出破坏 |
| `CONFIG_SLAB_FREELIST_HARDENED` | `y` | slab freelist 硬化 | 否 | 增强堆对象管理抗攻击性 |
| `CONFIG_SLAB_FREELIST_RANDOM` | `y` | slab freelist 随机化 | 否 | 降低堆布局可预测性 |
| `CONFIG_INIT_ON_ALLOC_DEFAULT_ON` | `y` | 新分配对象默认清零/初始化 | 否 | 降低残留数据暴露 |
| `CONFIG_VMAP_STACK` | `y` | 内核栈使用 vmapped stack | 否 | 改善栈越界检测/隔离 |
| `CONFIG_STRICT_DEVMEM` | `y` | 限制 `/dev/mem` 直接访问 | 否 | 降低物理内存直接探测面 |
| `kptr_restrict` | `0` | 控制 `%pK` 类 kernel pointer 输出 | 影响 `/proc`/日志表现 | 文档上 0 是“哈希后输出”，不是“全量明文放开” |
| `dmesg_restrict` | `1` | 限制非特权用户读内核日志 | 普通用户受限 | 减少日志泄漏 |
| `DEBUG_FS` | `y` 且已挂载 | 给开发者导出调试接口 | **当前 root-only** | 调试强，但暴露面大，且 ABI 不稳定 |
| `PROC_KCORE` | `y` | 提供内核 core image 视图 | **当前 root-only** | 强调试能力，同时非常敏感 |
| `KALLSYMS` / `KALLSYMS_ALL` | `y` / `y` | 提供内核符号名；`ALL` 还包括更多非代码符号 | `/proc/kallsyms` 普通用户看见地址为 0 | 调试有用，暴露策略必须谨慎 |
| `/boot/System.map-*` | world-readable | 某个内核镜像的符号地址表 | **是** | 在无 KASLR 系统上更敏感，因为更接近实际运行地址 |
| `perf_event_paranoid` | `2` | 限制普通用户使用 perf 事件 | 有限制地可用 | 限制 kernel profiling / 更高权限 perf 用法 |
| `perf_user_access` | `1` | RISC-V 用户态可通过 perf 读 PMU 计数 | 是 | 允许 perf 路径读计数，但非 perf 的直接 CSR 访问仍非法 |
| `unprivileged_bpf_disabled` | `2` | 限制非特权用户使用 BPF | 普通用户受限 | 缩小 BPF 面 |
| `userfaultfd` | `CONFIG_USERFAULTFD=y`，`unprivileged_userfaultfd=0` | 用户态处理缺页/内存事件 | 有限可用 | 限制 unprivileged 只能处理 user-mode faults |
| `io_uring` | `CONFIG_IO_URING=y`，`io_uring_disabled=0` | 高性能异步 I/O 接口 | **是** | 性能好，但内核攻击面更大 |
| THP | `CONFIG_TRANSPARENT_HUGEPAGE=y`，当前 `[always]` | 自动大页 | 是 | 主要是性能特性，也会改变页粒度/布局行为 |
| KSM | `CONFIG_KSM=y`，当前 `run=0` | 相同匿名页去重 | 当前未运行 | 省内存，但会引入共享/去重相关副作用 |

---

## 17. `perf_event_open + mmap(perf user page)` 是否一定需要 sudo

**不是一定需要 sudo。** 更准确地说，它取决于：

- `perf_event_paranoid`
- `CAP_PERFMON` / `CAP_SYS_ADMIN`
- 你要开的 perf 事件类型（用户态、内核态、系统范围、raw tracepoint 等）

官方文档对这块板当前值 `perf_event_paranoid=2` 的解释是：

- `>=1`：非特权用户不能做 CPU event access
- `>=2`：非特权用户不能做 kernel profiling

同时这块板还有：

- `perf_user_access = 1`

RISC-V 官方文档对它的含义是：

> 用户态可以**通过 perf** 读取 PMU 计数；如果不经过 perf，直接访问相关 CSR，会触发非法指令。

因此在这块板上应这样理解：

- `perf_event_open + mmap(perf user page)` **不是天然就要求 sudo**
- 但它**不是完全放开**，而是受 `perf_event_paranoid=2` 约束
- 对**同进程、用户态可见范围内**的 perf 计数，普通用户仍可能成功
- 对**内核 profiling / 更高权限范围**的 perf 用法，则会被限制

> 这里我只给你权限模型和板子现状，不给出更进一步的利用步骤。

---

## 18. KPTI / PTI 是什么？这块 RISC-V 板子上有没有证据表明它启用了

### 18.1 KPTI / PTI 的概念

- `PTI` = **Page Table Isolation**
- `KPTI` = 更常见的叫法，强调是把 **kernel page table** 和用户态执行时看到的页表尽量隔离

它的核心目标是：

> **用户态运行时，不再让完整的 kernel 映射常驻在同一套用户页表里。**

上游 x86 文档明确描述了这种设计：

- 内核维护一套完整内核页表
- 另有一套 userspace page tables
- 后者只保留最小限度的内核入口/切换所需映射，而不是完整 kernel mapping

### 18.2 这块板上我现在看到的证据

目前这块板上我确认到的是：

- `sync_kernel_mappings()` 会把 **kernel half PGD** 拷到进程页表中
- 当前 `config-6.6.119-th1520` 里**没有看到 PTI/KPTI 的启用证据**
- 在 `arch/riscv` 头文件搜索里，也**没有看到这块板当前 vendor headers 对应的 RISC-V PTI 实现证据**

因此当前可以给出一个稳妥结论：

> **这块板当前没有证据表明启用了类似 x86 KPTI/PTI 的“把 kernel half 从用户页表中隔开”的机制。**

### 18.3 这意味着什么

意味着当前这块板更接近“传统共享 kernel mappings”模型：

- 进程页表里有 kernel half 顶层映射
- 但权限位仍然阻止普通用户态直接访问内核页
- 它不是“用户能直接读内核”，也不是“PTI 已启用”

---

## 19. `kptr`、`kptr_restrict=0`、`DEBUG_FS`、`PROC_KCORE`、`KALLSYMS_ALL` 分别是什么

### 19.1 `kptr` / `kptr_restrict=0`

`kptr` 指的是内核指针输出控制，常见于 `%pK` 这类格式化输出。

官方文档说明：

- `kptr_restrict=0`：地址会被**哈希后输出**（等价于 `%p`）
- `kptr_restrict=1`：没有相应权限时输出 0
- `kptr_restrict=2`：一律输出 0

这块板当前是：

- `kptr_restrict=0`

但我实测 `/proc/kallsyms` 在普通用户会话里看到的地址仍然是 **0**。这说明：

- 板子当前对普通用户的**实际符号地址暴露仍然是收敛的**
- 不应简单地把 `kptr_restrict=0` 理解成“所有 kernel 地址都裸奔”

### 19.2 `DEBUG_FS`

`debugfs` 是给内核开发者导出调试信息用的文件系统。官方文档直说：

> 它不像 `/proc` 或 `sysfs` 那样有严格规则，开发者可以放各种调试信息进去。

这块板当前：

- `CONFIG_DEBUG_FS=y`
- `debugfs` 已挂载到 `/sys/kernel/debug`
- 但目录权限是 `drwx------ root root`

所以：

- **它确实存在于用户态文件系统里**
- 但**当前普通用户不能直接进**

### 19.3 `PROC_KCORE`

`/proc/kcore` 是“内核 core image”视图。官方 proc 文档把它列为：

- `kcore | Kernel core image`

这块板当前：

- `CONFIG_PROC_KCORE=y`
- `/proc/kcore` 权限是 `-r-------- root root`

所以：

- 这是很强的调试/取证接口
- 但当前对普通用户**不是直接开放的**

### 19.4 `KALLSYMS` / `KALLSYMS_ALL`

- `KALLSYMS`：让内核保留符号名信息
- `KALLSYMS_ALL`：在这个基础上还保留更多非 `.text` 范围符号（例如更多数据符号）

它们的意义主要是：

- 崩溃回溯可读
- 调试容易
- 观察内核符号更方便

但从安全角度：

- 如果地址暴露策略又很宽松，那它会提高符号级可见性
- 这就是为什么 `/proc/kallsyms`、`System.map`、`kptr_restrict` 往往要一起看

---

## 20. `/boot/System.map-6.6.119-th1520` 和 `/proc/kallsyms` 的意义

### 20.1 `/boot/System.map-6.6.119-th1520` 是什么

它是：

> **这个特定内核镜像的符号地址表**。

我在板子上实测到：

- `/boot/System.map-6.6.119-th1520` 为 `-rw-r--r--`
- 即 **所有用户可读**

样例内容：

- `_start = 0xffffffff80000000`
- `_stext = 0xffffffff80002000`
- `_etext = 0xffffffff80a50b4c`
- `_end = 0xffffffff8222a000`

### 20.2 为什么它重要

因为它告诉你：

- 某个符号叫什么
- 它在这个内核镜像里链接到了什么地址
- 内核 `.text` / `.rodata` / `.bss` 的大致边界在哪里

在**启用 KASLR** 的系统里，它更偏向“静态链接参考”。  
在你这块**没启用 KASLR** 的板子上，它就更接近“当前运行时地址布局参考”。

### 20.3 `/proc/kallsyms` 又是什么

`/proc/kallsyms` 更像：

> **运行中的内核符号视图**。

如果权限策略允许，它理论上比 `System.map` 更接近“实时运行状态”。  
但在你这块板子的普通用户会话里：

- `/proc/kallsyms` 地址字段是 0

所以当前普通用户能拿到的更有效地址参考仍然是：

- `/boot/System.map-*`

### 20.4 `kernel text` / `gadget` 是什么

- `kernel text`：内核可执行代码段，即 `.text`
- `gadget`：位于可执行代码中的**短指令片段**

从防守视角你只要这样理解就够了：

- `System.map`、`kallsyms`、`objdump`、`vmlinux` 等信息越完整
- 防守方调试越方便
- 但地址/符号信息控制不严时，也会增加对内核代码布局的可见性

这里我不展开任何进一步利用细节。

---

## 21. `sync_kernel_mappings()` 的作用，以及为什么它会被认为有安全含义

### 21.1 作用

它的直接作用非常简单：

- 当新进程创建页表时
- 把 `init_mm` 里的 kernel half 顶层目录项拷过去

这样做的好处是：

- 内核高半区映射结构统一
- 进入内核态时不需要从头构造 kernel half
- 实现简单、性能路径成熟

### 21.2 为什么会有安全含义

因为它意味着：

- 进程页表并不是“纯用户页表”
- 而是“用户半区 + 共享的 kernel half”

因此安全上会关注：

- 有没有额外地址泄漏
- 有没有越权页表修改
- 有没有硬件/微架构层面的旁路
- 有没有需要像 PTI 那样减少共享映射面的理由

但仍然强调一次：

> `sync_kernel_mappings()` 是**设计选择**，不是单独成立的漏洞条目。

---

## 22. `userfaultfd` / `io_uring` / THP / KSM / OpenSBI：它们分别是什么，当前板子状态如何

### 22.1 `userfaultfd`

官方文档定义：

- 让用户态接管某些内存缺页事件的处理
- 可用于按需分页、用户态 pager、迁移/快照等场景

这块板当前：

- `CONFIG_USERFAULTFD=y`
- `unprivileged_userfaultfd=0`

官方 vm sysctl 文档说明：

- 当值为 `0` 时，非特权用户只能处理 **user-mode faults**
- 且必须传 `UFFD_USER_MODE_ONLY`
- 这样做可以让某些漏洞更难利用

所以板子当前状态是：

> `userfaultfd` **存在**，但对非特权用户做了收缩，不是完全开放模式。

### 22.2 `io_uring`

`io_uring` 是 Linux 的高性能异步 I/O 接口。

这块板当前：

- `CONFIG_IO_URING=y`
- `io_uring_disabled=0`

官方文档明确写了：

- `io_uring_disabled=0`：所有进程都可以正常创建 `io_uring`
- 把它设为 `1` 或 `2` 的目的之一就是**缩小内核攻击面**

所以你这块板当前应理解为：

> `io_uring` 对普通用户是可达的，是一个真实存在的用户态可达内核接口面。

### 22.3 THP（Transparent Huge Pages）

THP 是透明大页支持。它主要是性能特性：

- 自动把合适的 4 KiB 页提升/折叠成更大的页
- 降低 TLB miss
- 降低缺页开销

这块板当前：

- `CONFIG_TRANSPARENT_HUGEPAGE=y`
- `/sys/kernel/mm/transparent_hugepage/enabled = [always] madvise never`

所以当前是：

> THP 处于系统级开启状态（`always`）。

它本身主要不是“攻击 API”，但会改变：

- 页粒度
- 缺页行为
- TLB / 内存管理侧表现

### 22.4 KSM（Kernel Samepage Merging）

KSM 是内核同页合并：

- 对内容完全一样的匿名页去重
- 典型目的是省内存
- 常见于虚拟化场景

这块板当前：

- `CONFIG_KSM=y`
- `/sys/kernel/mm/ksm/run = 0`

所以结论是：

> KSM 功能编进去了，但当前 **没有在运行**。

### 22.5 OpenSBI 是什么；这块板现在是什么路径

OpenSBI 是：

> RISC-V 在 **M-mode** 里提供 SBI 接口的固件层。

本地工作区里已有 OpenSBI 文档，我也已经整理到本地参考目录。OpenSBI 的 `FW_DYNAMIC` 文档说明：

- 它由前一阶段启动程序把“下一阶段入口 + 运行参数”等动态信息传给 OpenSBI

这块板当前实测结合本地文档可以这样理解：

| 项目 | 结果 |
|---|---|
| 当前 CPU/架构 | `riscv64`, `thead,c910`, `sv39` |
| 当前内核 | `6.6.119-th1520` |
| 启动方式 | **非 UEFI** |
| 固件/引导风格 | OpenSBI + extlinux / 非 UEFI 路径 |
| `/proc/device-tree/chosen/kaslr-seed` | **不存在** |

---

## 23. canonical address、bit38 和 bit47、以及为什么主 RAM 从 `0x00200000` 开始

### 23.1 canonical address 是什么

在 SV39 下，canonical address 指：

> `bits63:39` 必须全部等于 `bit38`

也就是：

- `bit38=0` 时，高位必须全 0
- `bit38=1` 时，高位必须全 1

不满足这个规则的，就是 non-canonical address。

### 23.2 bit38 和 bit47 是怎么“协作”的

最准确的说法是：

- **bit38 决定 SV39 地址是否合法**
- **bit47 只是你在看高低半区时常见到的一个“现象位”**

在 canonical 地址里：

| 情况 | bit38 | bit47 | 结果 |
|---|---:|---:|---|
| 用户态低半区 | 0 | 0 | 合法 |
| 内核态高半区 | 1 | 1 | 合法 |
| 中间大空洞 | 0/1 不匹配 | 可能 0 也可能 1 | **不合法** |

所以：

> **bit47 不是决定 SV39 合法性的根位；它只是 canonical 成立时会跟着“表现正确”。**

### 23.3 `0x0000_0000_0020_0000` 为什么是 2 MiB

先做纯数值换算：

- `0x0020_0000 = 0x20 * 0x10000 = 2 * 1024 * 1024`
- 所以它就是 **2 MiB**

### 23.4 为什么板子 RAM 从 2 MiB 起

对这块板当前我能**直接确认**的是：

- 设备树把主 RAM 起点写成了 `0x00200000`
- 低地址还有若干 reserved-memory / M-mode 保留区

另外，上游 RISC-V boot 文档明确要求：

- 内核放置应尽量满足 **PMD boundary** 对齐
- RV64 常见场景里是 **2 MiB 对齐**

因此可以做一个稳妥判断：

> 这块板把 RAM 从 `0x00200000` 开始，和 **2 MiB 对齐要求**、早期启动/固件保留区、低地址 carve-out 的设计是相容的。

但如果你要问“为什么偏偏不是 `0x00100000` 或 `0x00400000`”，那就属于更细的**板级固件/SoC memory map 设计问题**，需要再看厂商 DTS / bootloader / firmware 文档才能完全坐实。

---

## 24. 你问的几个问题，直接给结论版

| 问题 | 结论 |
|---|---|
| `mmap` 随机化位数是什么 | 是 `mmap` 区域基址随机偏移使用的 bit 数；本板编译默认 `18`，最大 `24` |
| 可以“一键关闭整个系统 PIE”吗 | **不能**。PIE 是编译/链接属性；可关的是 ASLR，不是把现有二进制都变成非 PIE |
| `PGD` 是什么 | 顶层页表页；这块板 SV39 下每个 PGD 项覆盖 1 GiB |
| “用户态页表里复制 kernel half 的 PGD 项”是什么意思 | 进程页表高半区顶层映射来自 `init_mm`，但仍受权限位保护 |
| `sync_kernel_mappings()` 在哪 | `arch/riscv/include/asm/pgalloc.h` |
| `TASK_SIZE = 0x4000000000` 在哪 | `arch/riscv/include/asm/pgtable.h` |
| 当前板子有没有 PTI/KPTI 证据 | **没有看到证据** |
| `perf_event_open + mmap(perf user page)` 必须 sudo 吗 | **不一定**；取决于 `perf_event_paranoid` 和能力位。本板当前受限但不是完全禁用 |
| `kptr_restrict=0` 是什么 | `%pK` 类地址输出控制为“哈希输出”模式，不等于“完全明文放开” |
| `DEBUG_FS` / `PROC_KCORE` / `KALLSYMS_ALL` 普通用户能直接用吗 | 这板上：`debugfs` root-only，`/proc/kcore` root-only，`/proc/kallsyms` 对普通用户地址为 0 |
| `io_uring` / `userfaultfd` / THP / KSM 是否对用户态可达 | `io_uring` 可达；`userfaultfd` 受限；THP 开着；KSM 编进内核但当前没跑 |
| `/boot/System.map-6.6.119-th1520` 为什么重要 | 它是该内核镜像的符号地址表；在无 KASLR 板子上尤其敏感 |
| canonical address 是什么 | SV39 下 `bits63:39 == bit38` 的地址 |
| `0x00200000` 为什么是 2 MiB | 十六进制换算就是 2 MiB；也与 RISC-V boot 文档里的 PMD/2 MiB 对齐习惯一致 |

---

## 25. 我已经额外整理到本地的参考资料

本次除了前面已经拉下来的：

- `board_docs_20260322/config-6.6.119-th1520`
- `board_docs_20260322/extlinux.conf`
- `board_docs_20260322/riscv_pgtable_notes.txt`

我还整理了一个本地文档包目录：

- `board_docs_20260322/local_board_doc_bundle/opensbi/README.md`
- `board_docs_20260322/local_board_doc_bundle/opensbi/fw_dynamic.md`
- `board_docs_20260322/local_board_doc_bundle/opensbi/thead-c9xx.md`
- `board_docs_20260322/UPSTREAM_REFERENCE_LINKS_20260322.md`

这样你后面看这块板时：

- 板级运行事实看 `SV39_VM_LAYOUT_AND_BOARD_VERIFICATION_20260322.md`
- 当前配置/引导/页表证据看 `board_docs_20260322/*`
- OpenSBI 本地文档看 `local_board_doc_bundle/opensbi/*`

---

## 26. 本节参考资料

- RISC-V VM layout（概念参考）：<https://docs.kernel.org/arch/riscv/vm-layout.html>
- RISC-V boot requirements（含 PMD / 2 MiB 对齐要求）：<https://docs.kernel.org/arch/riscv/boot.html>
- `/proc/sys/kernel/`：`kptr_restrict` / `perf_event_paranoid` / `perf_user_access` / `io_uring_disabled`：<https://docs.kernel.org/admin-guide/sysctl/kernel.html>
- `/proc/sys/vm/`：`mmap_rnd_bits` / `unprivileged_userfaultfd`：<https://docs.kernel.org/admin-guide/sysctl/vm.html>
- PTI/KPTI（x86 机制说明，用于理解概念）：<https://docs.kernel.org/arch/x86/pti.html>
- `debugfs`：<https://docs.kernel.org/filesystems/debugfs.html>
- `/proc` 文件系统（含 `kcore` / `ksyms` 表项）：<https://docs.kernel.org/filesystems/proc.html>
- `userfaultfd`：<https://docs.kernel.org/admin-guide/mm/userfaultfd.html>
- KSM：<https://docs.kernel.org/admin-guide/mm/ksm.html>
- THP：<https://docs.kernel.org/admin-guide/mm/transhuge.html>
