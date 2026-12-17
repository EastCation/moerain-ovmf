# 将 DUET 写入电脑磁盘

[手册目录](README.md) · [下载与校验](quick-start.md) · [已有 DUET？直接升级](duet-update.md)

## 先选对方案

| 目标磁盘的状态 | 应该怎么做 |
| --- | --- |
| 新 SSD、空白硬盘或可以全部清空的备用 U 盘 | 使用下方的整盘写入步骤。首次体验建议使用备用 U 盘。 |
| 已有 Windows、Linux 或重要数据，尚未安装 DUET | 将 DUET 写入**另一块**可清空的启动盘，从它引导现有的 x64 EFI 系统。不要把镜像写到系统盘的空闲区域或某个分区。 |
| 已有本项目的活动 FAT16 启动分区，根目录有 `EFILDR16` | 按[文件升级指南](duet-update.md)操作，跳过本页写盘步骤。 |

DUET 从磁盘加载，原厂 BIOS 仍负责最初的硬件初始化和选择启动盘。无需 BIOS 刷写工具。目标机器需要 x64 处理器、传统 BIOS 或可用的 CSM、BIOS 能读取的启动盘。以下流程适用于**逻辑扇区为 512 字节**的磁盘，包括 512e；不适用于原生 4Kn。

> **整盘写入会覆盖分区表。** 即使镜像只有 33 MiB，也可能让整块磁盘上的原分区无法访问。先把数据备份到另一块盘并确认能恢复。不要选中正在使用的 Linux Live 介质、WinPE U 盘、备份盘或存放 `.img` 的盘。

## 镜像写到了哪里？

![整盘镜像覆盖开头 33 MiB，包含 MBR 和 32 MiB 的活动 FAT16 分区](images/duet-layout.png)

`MoeRain-Duet-X201i.img` 是原始整盘镜像，自行编译时名为 `MoeRain-Duet.img`。两者都按以下布局生成：

| 位置 | 内容 |
| --- | --- |
| LBA 0 | 含启动代码和分区表的 MBR |
| LBA 2048–67583 | 32 MiB FAT16 主分区，类型 `0x06`，已设置活动标记，首扇区为 DUET PBR |
| FAT16 根目录 | `EFILDR16`、`MOERAIN.FV`；固件运行后可生成变量文件 `Efivar.bin` |
| 从 33 MiB 开始 | 大容量空盘的剩余空间，可另行分区 |

只把 `.img` 复制进文件系统，或把两个固件文件放到普通 FAT16 分区，都不会安装 MBR 和 PBR。下面的两种写入方法**任选一种**。

## 方法一：Linux Live 环境写入内置 SSD

以 Linux Mint Live 为例。先将已校验的镜像放到 Live 环境可读的位置，打开其所在目录的终端。

### 1. 确认目标盘

```bash
lsblk -o NAME,PATH,SIZE,MODEL,SERIAL,TRAN,TYPE,LOG-SEC,FSTYPE,MOUNTPOINTS
ls -l /dev/disk/by-id/
```

按容量、型号、序列号确认目标。以下使用稳定的磁盘 ID，示例占位符必须替换为本机实际值。选择 `TYPE=disk` 的**整盘**，不能带 `-part1` 等分区后缀。

```bash
disk='/dev/disk/by-id/ata-替换为目标盘的完整ID'
img='./MoeRain-Duet-X201i.img'
lsblk -o NAME,SIZE,MODEL,SERIAL,TYPE,LOG-SEC,MOUNTPOINTS "$disk"
sudo wipefs --no-act "$disk"
stat -c '%s bytes' "$img"
```

本版镜像应为 `34603008 bytes`。若磁盘身份不清楚、仍有要保留的分区、被用作交换空间或参与 RAID/LVM，请停止。若旧盘有 GPT，直接写入短镜像会留下盘尾备份 GPT；确认整盘可清空后，先在 GParted 中选中正确的盘，使用「设备 → 创建分区表 → msdos」清理旧布局，再重新核对设备。

### 2. 卸载目标盘分区并写入

在文件管理器中卸载目标盘上所有已挂载的分区，不要弹出整盘。再次运行 `lsblk`，确认目标盘各分区的 `MOUNTPOINTS` 为空。**下面的 `dd` 是实际写入步骤。**

```bash
sudo dd if="$img" of="$disk" bs=4M conv=fsync status=progress
```

仅在 `dd` 成功完成后继续。首次引导前比较写入内容，再让系统重新读取分区表：

```bash
sudo cmp -n "$(stat -c %s "$img")" "$img" "$disk"
sudo partprobe "$disk"
lsblk -o NAME,SIZE,FSTYPE,PARTTYPE,MOUNTPOINTS "$disk"
sudo fdisk -l "$disk"
```

`cmp` 成功时没有输出。若报错，先检查写入设备、介质和镜像。预期看到 `dos` 分区表、起始扇区 `2048`、带 `*` 启动标记的 32 MiB FAT16 分区。若内核仍显示旧布局，先关机再启动 Live 环境核对，避免按旧分区表操作。

## 方法二：Windows 写入备用 U 盘

1. 插入可清空的备用 U 盘。在 PowerShell 执行 `Get-Disk | Format-Table Number,FriendlyName,SerialNumber,Size,LogicalSectorSize,IsBoot,IsSystem`，按设备信息确认目标。不要选择 `IsBoot` 或 `IsSystem` 为真的磁盘。
2. 使用支持原始镜像写入的工具，例如 [balenaEtcher](https://etcher.balena.io/)。选择 **Flash from file**，打开 `.img`；在 **Select target** 中核对 U 盘型号和容量。
3. 点击 **Flash**，等待写入和验证完成。若工具无法选择内置系统盘，请使用上面的 Linux Live 方法，不要在正在运行的 Windows 中覆盖自身系统盘。
4. 如果 Windows 提示初始化或格式化磁盘，选择取消。在磁盘管理中确认出现 32 MiB 的 FAT16 活动分区，然后安全弹出。

## 首次启动

1. 关机。按需要接入 DUET 启动盘以及包含 EFI 系统或安装程序的介质。
2. 在 X201i 的 Lenovo 开机画面按 **F12**，选择写入 DUET 的硬盘或 USB HDD。其他机器选择传统 BIOS 启动项。无需为了改变 POST 显示去切换现有系统的 SATA 模式。
3. 看到 **MoeRain** 第一屏后按 **F2 / Del** 检查设置；第二屏按 **Esc** 可以选择 EFI 启动项或内置 Shell。能进入设置即说明磁盘引导链已经运行。
4. 选取 EFI 安装介质或已安装系统。Linux 启动后运行 `test -d /sys/firmware/efi && echo UEFI`，输出 `UEFI` 表示本次以 EFI 模式启动。

## 在大容量 SSD 上规划多系统

例如 120 GB 的空 SSD，首次写入后只有开头 33 MiB 用于 DUET。先确认 DUET 可以启动，再用分区工具在**未分配空间**中新建分区。不要重新建立分区表，也不要扩容、移动、格式化第一分区或改变其活动标记。

- **第一分区只放 DUET。** 需要存放 EFI 引导程序时，可在后面单独建立 FAT32 分区。支持 MBR 上 EFI 启动的 Linux 可使用类型 `0xEF` 的 EFI 系统分区，例如 512 MiB，挂载到 `/boot/efi`。
- **系统分区另建。** MBR 最多有四个主分区表项。多个系统可共享独立的 FAT32 引导分区，各自使用不同的 `EFI` 子目录。安装程序若要求清空整盘、转换 GPT 或写入 Legacy GRUB 到此盘 MBR，请先取消。
- **Windows 的 UEFI 安装通常要求 GPT。** 建议使用另一块 GPT 系统盘，DUET 保持在独立的 MBR 启动盘。现有仅支持 Legacy 的系统不会因安装 DUET 自动获得 EFI 引导程序。

下一步：[启动指定 EFI 文件和保存启动项](usage.md) · [启动故障排查](troubleshooting.md)
