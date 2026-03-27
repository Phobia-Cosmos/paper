# OpenSBI rdcycle Enablement (Meles 16GB)

This document records the exact commands used to build and flash a
new SPI NOR bootloader image with OpenSBI changes that enable rdcycle.

Note:
- The old `thead-u-boot/` source tree was removed during repository cleanup.
- Any remaining `thead-u-boot` build commands in this document are kept only as historical notes.
- For the current workflow, use the preserved binaries under `flash_images/`.

## 1) Build OpenSBI (v1.6)

```bash
cd /home/undefined/Desktop/paper/00_board_firmware/opensbi
make distclean
make PLATFORM=generic FW_DYNAMIC=y CROSS_COMPILE=riscv64-linux-gnu-
```

Output:
```
/home/undefined/Desktop/paper/00_board_firmware/opensbi/build/platform/generic/firmware/fw_dynamic.bin
```

## 1b) Build thead-opensbi (official T-Head, with HSM + logs)

This repo provides `light-ppu` HSM support and works reliably on Meles.
We added the same CSR log block into `lib/sbi/sbi_init.c`.

```bash
cd /home/undefined/Desktop/paper/00_board_firmware/thead-opensbi
make distclean
make PLATFORM=generic FW_DYNAMIC=y CROSS_COMPILE=riscv64-linux-gnu-
```

Output:
```
/home/undefined/Desktop/paper/00_board_firmware/thead-opensbi/build/platform/generic/firmware/fw_dynamic.bin
```

Collect it without overwriting existing images:
```bash
cp /home/undefined/Desktop/paper/00_board_firmware/thead-opensbi/build/platform/generic/firmware/fw_dynamic.bin \
  /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.thead-opensbi-log
```

## 1c) Build revyos-opensbi (official RevyOS, with logs)

This repo reports OpenSBI v1.6 and includes T-Head platform support.
We add the same CSR log block in `lib/sbi/sbi_init.c`.

```bash
cd /home/undefined/Desktop/paper/00_board_firmware/revyos-opensbi
make distclean
make PLATFORM=generic FW_DYNAMIC=y CROSS_COMPILE=riscv64-linux-gnu-
```

Output:
```
/home/undefined/Desktop/paper/00_board_firmware/revyos-opensbi/build/platform/generic/firmware/fw_dynamic.bin
```

Collect it without overwriting existing images:
```bash
cp /home/undefined/Desktop/paper/00_board_firmware/revyos-opensbi/build/platform/generic/firmware/fw_dynamic.bin \
  /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr

# 推荐：保存带“每 hart 放行 + keepcycle + M-mode 全量排疑 + mcountinh 极性自适配”修复的版本（用于修复 delta=0）
cp /home/undefined/Desktop/paper/00_board_firmware/revyos-opensbi/build/platform/generic/firmware/fw_dynamic.bin \
  /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-keepcycle-mmodefull-autopolarity

# 深度排疑版本：额外打印 SCYCLE/SHPMCOUNTER3/TIME/MCYCLECFG 相关探针日志
cp /home/undefined/Desktop/paper/00_board_firmware/revyos-opensbi/build/platform/generic/firmware/fw_dynamic.bin \
  /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-keepcycle-mmodefull-deepprobe
```

## 2) Build U-Boot (Meles 16GB) with OpenSBI

```bash
cd /home/undefined/Desktop/paper/00_board_firmware/thead-u-boot
make distclean

export OPENSBI=/home/undefined/Desktop/paper/00_board_firmware/opensbi/build/platform/generic/firmware/fw_dynamic.bin

make CROSS_COMPILE=riscv64-linux-gnu- light_milkv_meles_16g_defconfig
make CROSS_COMPILE=riscv64-linux-gnu- -j$(nproc)
```

Output:
```
/home/undefined/Desktop/paper/00_board_firmware/thead-u-boot/u-boot-with-spl.bin
```

## 3) Rename output and collect flash images

```bash
cd /home/undefined/Desktop/paper/00_board_firmware/thead-u-boot
cp u-boot-with-spl.bin u-boot-with-spl-meles-16g.bin

mkdir -p /home/undefined/Desktop/paper/00_board_firmware/flash_images
cp /home/undefined/Desktop/paper/00_board_firmware/thead-u-boot/u-boot-with-spl.bin \
  /home/undefined/Desktop/paper/00_board_firmware/flash_images/u-boot-with-spl-meles-16g.bin

# Optional: build with OpenSBI boot logs enabled
cp /home/undefined/Desktop/paper/00_board_firmware/thead-u-boot/u-boot-with-spl.bin \
  /home/undefined/Desktop/paper/00_board_firmware/flash_images/u-boot-with-spl-meles-16g-log.bin
cp /home/undefined/Downloads/meles/iw-single-line.bin \
  /home/undefined/Desktop/paper/00_board_firmware/flash_images/iw-single-line.bin
```

## 4) Flash SPI NOR (serial + cct)

```bash
sudo cct list -u /dev/ttyUSB0
sudo cct download -u /dev/ttyUSB0 -d ram0  -f /home/undefined/Desktop/paper/00_board_firmware/flash_images/iw-single-line.bin -v checksum -r
sudo cct download -u /dev/ttyUSB0 -d qspi0 -f /home/undefined/Desktop/paper/00_board_firmware/flash_images/u-boot-with-spl-meles-16g.bin -v checksum -r -t 1200

# If you want OpenSBI boot logs, flash the *-log.bin instead:
# sudo cct download -u /dev/ttyUSB0 -d qspi0 -f /home/undefined/Desktop/paper/00_board_firmware/flash_images/u-boot-with-spl-meles-16g-log.bin -v checksum -r -t 1200

## 4a) Flash SPI NOR (OpenSBI log build)

```bash
sudo cct list -u /dev/ttyUSB0
sudo cct download -u /dev/ttyUSB0 -d ram0  -f /home/undefined/Desktop/paper/00_board_firmware/flash_images/iw-single-line.bin -v checksum -r
sudo cct download -u /dev/ttyUSB0 -d qspi0 -f /home/undefined/Desktop/paper/00_board_firmware/flash_images/u-boot-with-spl-meles-16g-log.bin -v checksum -r -t 1200

## 4b) Replace SD-card fw_dynamic.bin (required on this board)

U-Boot on Meles loads `fw_dynamic.bin` from the SD card (`load_opensbi`), so
you must overwrite the SD-card copy with the rebuilt OpenSBI binary.

```bash
# On the host machine (copy to board)
scp /home/undefined/Desktop/paper/00_board_firmware/opensbi/build/platform/generic/firmware/fw_dynamic.bin \
  77-riscv:/tmp/fw_dynamic.bin

# On the board (backup then replace)
sudo cp /boot/fw_dynamic.bin /boot/fw_dynamic.bin.bak.log
sudo cp /tmp/fw_dynamic.bin /boot/fw_dynamic.bin
sudo sync

如果当前无法登录开发板（SSH/minicom 不可用），请用读卡器在主机上直接替换，参考 4c 的第 5 步。

## 4c) Restore stock OpenSBI from SD image (optional)

If you have the original SD image (e.g. `sdcard-meles-20251225_175245.img`), you
can extract its `fw_dynamic.bin` and put it back onto the SD card.

```bash
# 1) Attach the image as a loop device (no sudo required)
udisksctl loop-setup -f /home/undefined/Downloads/sdcard-meles-20251225_175245.img

# 2) Find the loop device and mountpoints
lsblk -o NAME,SIZE,TYPE,MOUNTPOINT | grep loop

# 3) Copy stock fw_dynamic.bin to workspace (loopX p2 is the boot partition)
cp /media/undefined/<img-boot-mount>/fw_dynamic.bin \
  /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.orig-20251225

# 4) Detach the loop device
udisksctl unmount -b /dev/loopXp2
udisksctl loop-delete -b /dev/loopX

# 5) Backup current SD-card fw_dynamic.bin, then replace (requires sudo)
# 方法 A: 已知 SD 卡挂载点
sudo cp /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.bak.log
sudo cp /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.orig-20251225 \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin
sudo sync

# 使用 thead-opensbi (带 HSM + CSR 日志) 替换
sudo cp /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.bak.thead
sudo cp /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.thead-opensbi-log \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin
sudo sync

# 方法 B: 通用写法（挂载点不同时使用）
# sudo cp /media/undefined/<sd-boot-mount>/fw_dynamic.bin \
#   /media/undefined/<sd-boot-mount>/fw_dynamic.bin.bak.log
# sudo cp /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.orig-20251225 \
#   /media/undefined/<sd-boot-mount>/fw_dynamic.bin
# sudo sync
```

## 4d) SD 上保留多个 OpenSBI 并切换

U-Boot 只会加载 `/boot/fw_dynamic.bin`，切换版本就是把目标文件复制成
`/boot/fw_dynamic.bin`。

### 方案 A: 读卡器在主机上操作

```bash
# 备份当前可启动版本为 official
sudo cp /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.official

# 保存 upstream v1.6 (随机 hart) 版本
sudo cp /home/undefined/Desktop/paper/00_board_firmware/opensbi/build/platform/generic/firmware/fw_dynamic.bin \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.random

# 保存 thead-opensbi (带 HSM + CSR 日志 + boot-hart-id 修复) 版本
sudo cp /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.thead-opensbi-log-hsm-csr-fdt \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.thead

# 保存 revyos-opensbi (官方 RevyOS + 强制放行 CSR + keepcycle + M-mode 全量排疑 + 自适配) 版本
sudo cp /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-keepcycle-mmodefull-autopolarity \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.revyos

sudo sync

# 切换示例：切到随机 hart 版本
sudo cp /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.random \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin

sudo cp /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.official \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin

sudo cp /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.thead \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin

sudo cp /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin.revyos \
  /media/undefined/592e429a-428f-4ca2-a1fd-a42a3d653c33/fw_dynamic.bin

sudo sync
```

### 方案 B: 在开发板上操作（SSH/minicom 可登录时）

```bash
# 先把文件传到板子
scp /home/undefined/Desktop/paper/00_board_firmware/opensbi/build/platform/generic/firmware/fw_dynamic.bin \
  77-riscv:/tmp/fw_dynamic.bin.random
scp /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.thead-opensbi-log-hsm-csr-fdt \
  77-riscv:/tmp/fw_dynamic.bin.thead
scp /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-keepcycle-mmodefull-autopolarity \
  77-riscv:/tmp/fw_dynamic.bin.revyos

# 备份并存多版本
sudo cp /boot/fw_dynamic.bin /boot/fw_dynamic.bin.official
sudo cp /tmp/fw_dynamic.bin.random /boot/fw_dynamic.bin.random
sudo cp /tmp/fw_dynamic.bin.thead /boot/fw_dynamic.bin.thead
sudo cp /tmp/fw_dynamic.bin.revyos /boot/fw_dynamic.bin.revyos
sudo sync

# 切换示例：切到官方版本
sudo cp /boot/fw_dynamic.bin.official /boot/fw_dynamic.bin
sudo sync
```

## 7) PMU register reference

See: `/home/undefined/Desktop/paper/00_board_firmware/PMU_REGISTERS.md`

## 8) Boot chain & build relationships (U-Boot / SPL / OpenSBI)

### Roles
- **SPL (U-Boot SPL)**: tiny first-stage loader from SPI NOR, initializes DRAM and
  loads the next stage.
- **OpenSBI (M-mode)**: firmware that configures M-mode CSRs and provides SBI services.
- **U-Boot proper (S-mode)**: bootloader that loads Linux, DTB, initrd.

### Are OpenSBI and U-Boot built separately?
Yes. OpenSBI is built first to produce `fw_dynamic.bin`. U-Boot is built after and
**packs** OpenSBI into a FIT image.

### Why build OpenSBI first?
U-Boot’s FIT image generator (`mkimage_fit_opensbi.sh`) embeds `fw_dynamic.bin`.
So OpenSBI must exist before U-Boot is packaged.

### Bootloader vs OpenSBI
OpenSBI is the M-mode firmware. U-Boot is a bootloader running in S-mode.
They are different layers; U-Boot cannot set M-mode CSRs.

### What is `fw_dynamic.bin`?
It is the OpenSBI firmware binary used by U-Boot to start the system in S-mode.

### Why does U-Boot load `fw_dynamic.bin` from SD?
On this board, U-Boot environment includes:
`load_opensbi=... fw_dynamic.bin` (from SD). That means OpenSBI on SD overrides
the SPI NOR copy. This is why replacing `/boot/fw_dynamic.bin` is required.

### Where can `fw_dynamic.bin` live?
1) **SPI NOR image** (inside `u-boot-with-spl*.bin`) — used by SPL/boot.
2) **SD card** (`/boot/fw_dynamic.bin`) — **overrides** SPI NOR on this board.

### If only OpenSBI changes, do we need to flash SPI NOR?
Not strictly. You can replace only `/boot/fw_dynamic.bin` on SD card and reboot.
Flashing SPI NOR is still useful to keep SPL/U-Boot in sync and for recovery.

### What do the flash files do?
- **`iw-single-line.bin`**: a RAM loader used by `cct` to start flashing SPI NOR.
- **`u-boot-with-spl-meles-16g*.bin`**: SPL + U-Boot (and bundled OpenSBI)
  stored in SPI NOR.

### Additional clarifications (Q&A)

**Q: U-Boot image contains OpenSBI and “other things”. What are they?**
- `u-boot-with-spl*.bin` contains:
  - SPL (first-stage loader)
  - U-Boot proper (second-stage bootloader)
  - a FIT image which embeds OpenSBI (`fw_dynamic.bin`) and U-Boot payload
  - U-Boot environment and board init code

**Q: Is SPL just U-Boot?**
- SPL is a *small* U-Boot build used only for early initialization (DDR, storage). It
  then loads the full U-Boot proper. They are different binaries built from the same
  source tree.

**Q: Which stage loads OpenSBI?**
- SPL/U-Boot loads OpenSBI. On this board, U-Boot also loads `fw_dynamic.bin` from
  SD card at boot (`load_opensbi=... fw_dynamic.bin`).

**Q: Why are SPL and U-Boot built and concatenated together?**
- SPI NOR expects a single image. The build system concatenates SPL and U-Boot so
  BootROM can load SPL first and then continue into U-Boot proper.

**Q: Is there a fixed first-stage loader on the board?**
- Yes. The SoC BootROM is fixed in hardware and always runs first. It loads SPL from
  SPI NOR.

**Q: Did we modify `iw-single-line.bin`?**
- No. It is a fixed RAM loader used by `cct` for flashing; we did not change it.

**Q: Did we modify SPL or U-Boot source code?**
- We modified **OpenSBI** only. U-Boot/SPL were rebuilt to *package* the updated
  OpenSBI binary; their sources were not changed.

**Q: Can we avoid reflashing SPI NOR and just update SD?**
- Yes, for OpenSBI-only changes, you can copy the new `fw_dynamic.bin` to
  `/boot/fw_dynamic.bin` on the SD card. U-Boot will load it on boot. Reflashing SPI
  NOR is optional but useful for recovery consistency.
```
```
```

## 5) Verify rdcycle after reboot

```bash
cd ~/paper/02_channels_and_primitives
make CC=riscv64-linux-gnu-gcc
./bin/exp_probe_capabilities
```

## 6) Verify OpenSBI CSR log output (log build only)

After flashing the *-log.bin image, capture serial boot logs and confirm
the new CSR lines are printed. Example check:

```bash
grep -n "MCOUNTEREN\|MCOUNTINHIBIT\|MCOUNTERWEN" boot.log
```

Expected lines (examples):
```
MCOUNTEREN                 : 0x...
MCOUNTINHIBIT              : 0x...
MCOUNTERWEN (thead)        : 0x...
SHPMINHIBIT (thead)        : 0x...
MHPMCR (thead)             : 0x...
```

---

## 7) 修复 Boot HART ID 问题 (随机 hart 导致启动卡死)

### 问题描述

某些 U‑Boot/OpenSBI 构建会出现 `Boot HART ID` 随机变化（0/1/2/3）的情况，导致：
- 从非 0 号 hart 启动时，Linux 在 `smp: Bringing up secondary CPUs` 阶段卡死
- 可能伴随 `soft lockup - CPU#0 stuck` 或 `handle_softirqs` 报错

原因：
- OpenSBI 的 HSM (Hardware State Manager) 初始化不完整（`Platform HSM Device : ---`）
- U‑Boot 未固定 `boot-hart-id` 参数

### 解决方案 1: 临时修复 (不重编译)

在 U‑Boot 串口控制台中执行以下命令，强制使用 hart0 启动：

```
Hit any key to stop autoboot: 0
Milk-V Meles 16G# mmc dev 1
Milk-V Meles 16G# ext4load mmc 1:2 ${fdt_addr_r} /dtbs/linux-image-6.6.119-th1520/thead/th1520-milkv-meles-16g.dtb
Milk-V Meles 16G# fdt addr ${fdt_addr_r}
Milk-V Meles 16G# fdt resize 0x1000
Milk-V Meles 16G# fdt set /chosen boot-hart-id <0x0>
Milk-V Meles 16G# fdt print /chosen
```

如果出现 `Unrecognized filesystem type` 或 `FDT_ERR_BADMAGIC`，说明 DTB 没有被正确加载。
请先确认 boot 分区和文件系统类型，然后再加载 DTB：

```
Milk-V Meles 16G# mmc rescan
Milk-V Meles 16G# part list mmc 1

# RevyOS 镜像中 boot 分区通常是 2
Milk-V Meles 16G# ext4ls mmc 1:2 /

# 备用检查
Milk-V Meles 16G# ext4ls mmc 1:4 /

# 尝试 FAT 分区
Milk-V Meles 16G# fatls mmc 1:1 /
```

找到能列出 `/extlinux` 或 `/dtbs` 的分区后，用对应命令加载：

```
# EXT4 示例 (boot 分区为 2)
Milk-V Meles 16G# ext4load mmc 1:2 ${fdt_addr_r} /dtbs/linux-image-6.6.119-th1520/thead/th1520-milkv-meles-16g.dtb
Milk-V Meles 16G# fdt addr ${fdt_addr_r}
Milk-V Meles 16G# fdt resize 0x1000

# FAT 示例
Milk-V Meles 16G# fatload mmc 1:1 ${fdt_addr_r} /dtbs/linux-image-6.6.119-th1520/thead/th1520-milkv-meles-16g.dtb
Milk-V Meles 16G# fdt addr ${fdt_addr_r}
Milk-V Meles 16G# fdt resize 0x1000

如果出现 `FDT_ERR_NOSPACE`，表示 DTB 空间不够，执行 `fdt resize 0x1000` 后重试 `fdt set`。
```

然后手动启动 Linux（不要用 `run bootcmd`，否则会重新加载 DTB 覆盖修改）：

```
Milk-V Meles 16G# ext4load mmc 1:2 ${kernel_addr_r} /vmlinuz-6.6.119-th1520
Milk-V Meles 16G# ext4load mmc 1:2 ${ramdisk_addr_r} /initrd.img-6.6.119-th1520
Milk-V Meles 16G# setenv bootargs "root=PARTUUID=80a5a8e9-c744-491a-93c1-4f4194fd690b console=ttyS0,115200"
# 使用 raw initrd 时，需要带上大小，否则会报 Wrong Ramdisk Image Format
Milk-V Meles 16G# booti ${kernel_addr_r} ${ramdisk_addr_r}:${filesize} ${fdt_addr_r}
```

如果这里出现 `Unrecognized filesystem type`，说明分区或文件系统不匹配。RevyOS 镜像中 boot 分区是 2，使用 `ext4load mmc 1:2`。

如果出现 `Wrong Ramdisk Image Format`，说明没有给出 initrd 大小：

```
Milk-V Meles 16G# booti ${kernel_addr_r} ${ramdisk_addr_r}:${filesize} ${fdt_addr_r}
```

也可以临时不加载 initrd（不推荐，但可用于验证）：

```
Milk-V Meles 16G# booti ${kernel_addr_r} - ${fdt_addr_r}
```

如果出现 `Bad gzipped data` 或 `failed to decompress kernel image`：
- 确认内核和 initrd 从 boot 分区 (mmc 1:2) 重新加载
- 明确设置加载地址，避免环境变量为空导致加载到 0x0

```
Milk-V Meles 16G# setenv kernel_addr_r 0x20000000
Milk-V Meles 16G# setenv ramdisk_addr_r 0x18ac0000
Milk-V Meles 16G# setenv fdt_addr_r 0x03800000

Milk-V Meles 16G# ext4load mmc 1:2 ${kernel_addr_r} /vmlinuz-6.6.119-th1520
Milk-V Meles 16G# ext4load mmc 1:2 ${ramdisk_addr_r} /initrd.img-6.6.119-th1520
Milk-V Meles 16G# booti ${kernel_addr_r} ${ramdisk_addr_r}:${filesize} ${fdt_addr_r}
```

如果卡在 `Starting kernel ...` 或 `## fdt has no reset_sample` 后无输出：
- 这通常不是错误，说明内核已跳转，但控制台参数可能没生效或早期卡死。
- 先检查 `bootargs` 是否完整，并加上 `earlycon` 方便观察早期日志。

```
Milk-V Meles 16G# printenv bootargs
Milk-V Meles 16G# setenv bootargs "root=PARTUUID=80a5a8e9-c744-491a-93c1-4f4194fd690b console=ttyS0,115200 earlycon=uart8250,mmio32,0xffe7014000"
Milk-V Meles 16G# booti ${kernel_addr_r} ${ramdisk_addr_r}:${filesize} ${fdt_addr_r}
```

如果仍然无输出，可能是 **OpenSBI 的 boot hart 和 DTB 的 `boot-hart-id` 不一致**。
注意：在 U‑Boot 中修改 `boot-hart-id` 只影响 Linux，**不会改变 OpenSBI 已经选定的 boot hart**。
请根据 OpenSBI 日志中的 `Boot HART ID` 来设置同样的值。

示例（如果 OpenSBI 日志显示 Boot HART ID : 2）：

```
Milk-V Meles 16G# fdt set /chosen boot-hart-id <0x2>
Milk-V Meles 16G# fdt print /chosen
Milk-V Meles 16G# booti ${kernel_addr_r} ${ramdisk_addr_r}:${filesize} ${fdt_addr_r}
```

如果仍然无输出，可临时禁用 SMP 进行定位（仅用于排查）：

```
Milk-V Meles 16G# setenv bootargs "root=PARTUUID=80a5a8e9-c744-491a-93c1-4f4194fd690b console=ttyS0,115200 earlycon=uart8250,mmio32,0xffe7014000 nosmp"
Milk-V Meles 16G# booti ${kernel_addr_r} ${ramdisk_addr_r}:${filesize} ${fdt_addr_r}
```

如果 `${kernel_addr_r}` 或 `${ramdisk_addr_r}` 未定义，使用以下地址：

```
Milk-V Meles 16G# setenv kernel_addr_r 0x20000000
Milk-V Meles 16G# setenv ramdisk_addr_r 0x18ac0000
```

### 解决方案 2: 永久修复 (修改 DTB)

在 Linux 主机上，使用 `fdtput` 修改 SD 卡中的 DTB 文件：

```bash
# 挂载 SD 卡 boot 分区
sudo mount /dev/sdX1 /mnt

# 修改 DTB，添加 boot-hart-id
sudo fdtput -t i /mnt/dtbs/linux-image-6.6.119-th1520/thead/th1520-milkv-meles-16g.dtb /chosen boot-hart-id 0

# 验证修改
sudo fdtget -t i /mnt/dtbs/linux-image-6.6.119-th1520/thead/th1520-milkv-meles-16g.dtb /chosen boot-hart-id

sudo umount /mnt
```

### 解决方案 3: U‑Boot 自动匹配 boot-hart-id (推荐)

让 U‑Boot 自动把 `/chosen/boot-hart-id` 设置为当前 hart，并把 OpenSBI 的
`boot_hart` 一并设置为同样的值。这样即使 boot hart 随机，也不会错配。

已在源码中加入该修复，重新编译并烧录即可生效：

```bash
cd /home/undefined/Desktop/paper/00_board_firmware/thead-u-boot

export OPENSBI=/home/undefined/Desktop/paper/00_board_firmware/opensbi/build/platform/generic/firmware/fw_dynamic.bin
make CROSS_COMPILE=riscv64-linux-gnu- light_milkv_meles_16g_defconfig
make CROSS_COMPILE=riscv64-linux-gnu- -j$(nproc)

cp u-boot-with-spl.bin /home/undefined/Desktop/paper/00_board_firmware/flash_images/u-boot-with-spl-meles-16g-autohart.bin
```

然后重新烧录 SPI NOR：

```bash
sudo cct download -u /dev/ttyUSB0 -d ram0 -f /home/undefined/Desktop/paper/00_board_firmware/flash_images/iw-single-line.bin -v checksum -r
sudo cct download -u /dev/ttyUSB0 -d qspi0 -f /home/undefined/Desktop/paper/00_board_firmware/flash_images/u-boot-with-spl-meles-16g-autohart.bin -v checksum -r -t 1200
```

### 解决方案 4: 重新编译 U‑Boot 固定 boot-hart-id = 0

在 U‑Boot 源码中设置默认的 boot-hart-id=0，然后重新编译烧录（参见上文第 2-4 步）。

### 如何判断是否遇到此问题

查看启动日志，如果出现以下情况则需要修复：

```
# Boot HART 不是 0
Domain0 Boot HART           : 1  (或 2, 3)
Boot HART ID                : 1

# 或 HSM 设备显示为空
Platform HSM Device         : ---

# 或启动卡在 SMP 阶段
smp: Bringing up secondary CPUs ...
[   22.549817] watchdog: BUG: soft lockup - CPU#0 stuck for 21s!
```

正常工作的日志应该显示：
```
Domain0 Boot HART           : 0
Boot HART ID                : 0
Platform HSM Device         : light-ppu
```

## 9) RevyOS forcecsr 可启动但 `delta=0` 的处理清单（2026-03-03）

症状：系统可启动，但 `rdcycle/rdinstret` 在内核和用户态都不增长（`delta=0`）。

根因（本仓库已定位）有两层：
- `revyos-opensbi` 里强制放行计数器逻辑早期只在 cold boot 生效，属于 **per-hart CSR** 问题；
- Linux 运行期通过 SBI PMU 停止计数器时，会把 fixed counter(0/2) 的 `MCOUNTINHIBIT` 重新置位，导致 `rdcycle/rdinstret` 回到静止值。
- T-Head 私有 PMU 门控（`MHPMER/SHPMER`）未显式打开时，也可能导致计数器表面可读但不递增。

### 已合入的修复点

- 文件：`boot/revyos-opensbi/platform/generic/thead/thead-generic.c`
- 关键改动：
  - `thead_force_counters()` 改为 cold/warm 都执行（每个 hart 生效）
  - 只操作 `cycle/time/instret` 的掩码 `0x7`，不再全量覆盖 `0xffffffff`
  - 在 `final_init` 中保持调用，确保次级 hart 启动路径也会触达
- 文件：`boot/revyos-opensbi/lib/sbi/sbi_pmu.c`
- 关键改动：
  - 在 `pmu_ctr_stop_hw()` 中对 fixed counter 0/2（cycle/instret）不再执行 inhibit
  - 若发现 bit 已被置位，会主动清掉，保持 `rdcycle/rdinstret` 持续递增
- 文件：`boot/revyos-opensbi/platform/generic/thead/thead-generic.c`
- 新增 M-mode 全量排疑：
  - 强制 `MHPMCR/SHPMCR` 置位 `0x2c03`
  - 强制 `MHPMER/SHPMER` 打开（`|= ~0UL`）
  - TH1520 quirk 加入 `THEAD_PMU`，确保 PMU 设备注册
  - 增加 M-mode 自测日志：`mcycle_delta/minstret_delta`（若这里仍为 0，则问题仍在 M-mode）

### 你现在需要执行的步骤

1) 重新编译 revyos-opensbi

```bash
cd /home/undefined/Desktop/paper/00_board_firmware/revyos-opensbi
make PLATFORM=generic FW_DYNAMIC=y CROSS_COMPILE=riscv64-linux-gnu- -j$(nproc)
```

2) 备份并替换 SD 卡上的 `fw_dynamic.bin`（本板子实际以 SD 上 OpenSBI 为准）

```bash
# 在开发板上
sudo cp /boot/fw_dynamic.bin /boot/fw_dynamic.bin.bak.$(date +%Y%m%d-%H%M%S)

# 从主机拷贝新固件到板子（示例）
scp /home/undefined/Desktop/paper/00_board_firmware/flash_images/fw_dynamic.bin.revyos-opensbi-forcecsr-perhart-mmodefull-fixedmap \
  hotspot-riscv:/tmp/fw_dynamic.bin.revyos.perhart

# 在开发板上替换
sudo cp /tmp/fw_dynamic.bin.revyos.perhart /boot/fw_dynamic.bin.revyos
sudo cp /boot/fw_dynamic.bin.revyos /boot/fw_dynamic.bin
sudo sync 
sudo reboot
```

3) 重启后优先做 per-cpu 验证（先看内核，再看用户态）

```bash
cd ~/rsb_depth_check_riscv/untested/counter_check
sudo insmod counter_check.ko enable_user=1 test_rdcycle=1
sudo dmesg | grep "counter_check: cpu"
./rdcycle_user
```

4) 用户态补充验证（避免迁移干扰）

```bash
taskset -c 0 ./rdcycle_user
taskset -c 1 ./rdcycle_user
taskset -c 2 ./rdcycle_user
taskset -c 3 ./rdcycle_user
```

若某个核心仍出现 `delta=0`，说明该 hart 的 PMU gate 仍未打开，需要抓串口日志确认 `MHPMCR/SHPMCR/SHPMINHIBIT` 实际值。

额外检查（M-mode 自测）：
- 在 OpenSBI 串口日志中确认存在：
  - `thead: hartX mcycle_delta=... minstret_delta=...`
- 若首条仍为 0，还应检查是否出现：
  - `thead: hartX alt(mcountinh|=0x5) mcycle_delta=... minstret_delta=...`
  - `thead: hartX using alternate mcountinh polarity for CY/IR`
- 深度排疑镜像还应检查：
  - `thead: hartX probe scycle_delta=... shpmcounter3_delta=... time_delta=...`
  - `thead: hartX smcntrpmf=...`
  - `thead: hartX before/after mcyclecfg=... minstretcfg=...`
- 若该行中 delta 仍为 0，优先继续查 M-mode；若该行 > 0 而 Linux 仍为 0，再转 S-mode 内核路径。
