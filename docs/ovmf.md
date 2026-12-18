# 在 QEMU、KVM、Proxmox VE 和虚拟平台中使用 OVMF

[手册目录](README.md) · [下载与校验](quick-start.md) · [设置与按键](usage.md)

要让虚拟机直接运行 MoeRain UEFI，使用本页的 `.fd` 文件。如果要模拟 X201i 的 Legacy BIOS 启动链，请改用 [SeaBIOS + DUET 磁盘镜像](quick-start.md)。

本页同时给出 x86-64、ARM64（QEMU `virt`）和 RISC-V RV64（RV64Emu）三种虚拟平台的启动方法。三个平台都使用分离式 CODE / VARS 变量盘：CODE 可以只读共享，VARS 请为每台虚拟机复制一份私有副本。`.fd` 是虚拟机固件，不能刷入 X201i 主板。

## QEMU：分离式 pflash

将同一版本的 `OVMF_CODE.fd` 和 `OVMF_VARS.fd` 放到工作目录。前者是只读固件代码，可以共享；后者是变量模板，**每台虚拟机只在首次创建时复制一次**。

![两台虚拟机共享只读 CODE，分别使用从 VARS 模板复制的独立可写变量盘](images/ovmf-pflash.png)

```bash
cp -n OVMF_VARS.fd vm01_VARS.fd
```

Windows PowerShell 可用 `Copy-Item .\OVMF_VARS.fd .\vm01_VARS.fd`，只在目标文件尚不存在时执行。启动测试：

```sh
qemu-system-x86_64 -machine q35 -m 1024 -drive if=pflash,format=raw,unit=0,readonly=on,file=OVMF_CODE.fd -drive if=pflash,format=raw,unit=1,file=vm01_VARS.fd -netdev user,id=n0 -device virtio-net-pci,netdev=n0,romfile=
```

Linux 主机已启用 KVM 且当前用户可访问 `/dev/kvm` 时，可追加 `-accel kvm`。上述命令没有系统盘，可直接按 F2 或 Esc 测试。要引导现有 qcow2，请在虚拟机关机、磁盘未被其他进程使用时追加 `-drive file=vm01.qcow2,format=qcow2,if=virtio`。测试副本可追加 `,snapshot=on` 到系统盘参数。

重启仍要传入同一份 `vm01_VARS.fd`。升级前关机并备份，保持原变量盘和新代码的容量、布局兼容。合并版 `OVMF.fd` 可用 `qemu-system-x86_64 -machine q35 -m 1024 -bios OVMF.fd` 快速查看界面；需要跨次启动保存设置时用上面的双 pflash 方式。

## ARM64：QEMU virt

ARM64 固件基于 `ArmVirtPkg/ArmVirtQemu.dsc` 构建，默认使用 Modern 单屏 Logo、简体中文设置和内置 EFI Shell，版本字符串为 `MoeRain OVMF 1.0`。发布文件是 `MoeRain-OVMF-ARM64-CODE.fd` 和 `MoeRain-OVMF-ARM64-VARS.fd`，每个 64 MiB，对应 QEMU `virt` 的两个 pflash 插槽。

```sh
cp -n MoeRain-OVMF-ARM64-VARS.fd arm64_VARS.fd
qemu-system-aarch64 -machine virt -cpu max -m 1024 -smp 2 -nic none \
  -drive if=pflash,format=raw,readonly=on,file=MoeRain-OVMF-ARM64-CODE.fd \
  -drive if=pflash,format=raw,file=arm64_VARS.fd \
  -device virtio-gpu-pci -device virtio-keyboard-pci
```

Windows 上用 `Copy-Item .\MoeRain-OVMF-ARM64-VARS.fd .\arm64_VARS.fd` 复制变量盘。出现品牌 Logo 后约 4 秒内按 **F2 / Del** 进入中文设置，按 **Esc** 打开中文启动菜单，按其他键跳过等待；无系统盘且不按键时会进入内置 EFI Shell。上面的命令使用 `-nic none` 禁用网卡，并让 QEMU 使用默认图形窗口；无桌面环境可加 `-display none`，配合串口或 QMP 截屏验证。重启或换用另一台虚拟机时继续使用同一份 `arm64_VARS.fd`，修改语言后重启应保留，且 CODE 文件不会被修改。

| ARM64 中文设置 | ARM64 启动菜单 |
| --- | --- |
| ![ARM64 QEMU 中的 MoeRain 中文设置主页](images/arm64-setup.png) | ![ARM64 启动菜单显示 EFI 固件设置和内置 EFI Shell](images/arm64-menu.png) |

## RISC-V RV64：RV64Emu

RV64 固件基于 `OvmfPkg/RiscVVirt/RiscVVirtQemu.dsc` 构建，使用 OpenSBI `fw_dynamic` 和两个 32 MiB flash 区。发布文件是 `MoeRain-OVMF-RV64-CODE.fd` 和 `MoeRain-OVMF-RV64-VARS.fd`，同样使用 Modern 单屏 Logo、简体中文设置和内置 EFI Shell。

在 RV64Emu 的 Settings 页选择 OpenSBI、EDK II code flash 和私有变量盘，再到 Display 页点击 **Power on**；也可以直接使用命令行：

```bat
copy MoeRain-OVMF-RV64-VARS.fd rv64_VARS.fd
H:\RV64Emu\target\release\RV64Emu.exe --gui ^
  --opensbi F:\qemu\share\opensbi-riscv64-generic-fw_dynamic.bin ^
  --uefi MoeRain-OVMF-RV64-CODE.fd ^
  --uefi-vars rv64_VARS.fd ^
  --memory 1024 --gpu
```

Logo 显示约 4 秒，期间按 **F2 / Del** 进入设置，按 **Esc** 打开启动菜单；启动菜单中可选择 `EFI 固件设置` 或 `内置 EFI Shell`。不按键则继续启动，没有可启动系统时进入内置 EFI Shell。RV64Emu 当前把变量修改保存在本次 GUI 进程内，按 **Reset** 后仍会保留，但不会回写 `--uefi-vars` 指向的文件；关闭并重新启动模拟器时会重新读取该文件的初始内容。这是模拟器的变量盘实现方式，不是固件没有保存。

| RV64 中文设置 | RV64 启动菜单 |
| --- | --- |
| ![RV64Emu 中的 MoeRain 中文设置主页](images/rv64-setup.png) | ![RV64Emu 启动菜单显示 EFI 固件设置和内置 EFI Shell](images/rv64-menu.png) |

## Proxmox VE（PVE）

`build.bat PVE` 生成面向虚拟硬件的 OVMF，包含 PVSCSI、MPT / LSI SCSI、TPM 2.0 支持、IPv6、TLS 和 HTTP Boot。具体配置页取决于虚拟机实际连接的设备，例如 TPM 功能需要虚拟 TPM。

PVE 界面的 **BIOS → OVMF (UEFI)** 默认仍使用宿主机随附的固件。上传 `.fd` 到 ISO 存储或仅添加 EFI Disk 并不会切换到 MoeRain。下面是一种适用于支持 `args` 的独立测试 VM 的配置方式，先在测试节点验证，避免改动宿主机的系统固件包。

1. 新建或克隆一台已关机的 x86-64 测试 VM，使用 Q35，记录 VMID。下面以 `900` 为例。保留原 VM 配置和磁盘备份。
2. 在节点上执行 `qm config 900`。为避免 PVE 自动添加另一对 pflash，选择 **SeaBIOS** 作为配置基线，使用没有 EFI Disk、没有自定义 `args` 的测试 VM。执行 `qm showcmd 900 --pretty`，确认没有 `-bios`、`pflash` 或 `-firmware` 参数冲突；不满足时不要套用下面的命令。
3. 在节点上将两个已校验的 `.fd` 上传到独立目录，例如 `/var/lib/moerain/`。为 VM 900 复制私有变量盘，确保 QEMU 进程能读取代码并写入该副本。以下命令在 PVE 节点的 root 终端运行：

```bash
cd /var/lib/moerain
cp -n OVMF_VARS.fd vm900_VARS.fd
qm set 900 --args '-drive if=pflash,format=raw,unit=0,readonly=on,file=/var/lib/moerain/OVMF_CODE.fd -drive if=pflash,format=raw,unit=1,file=/var/lib/moerain/vm900_VARS.fd'
qm showcmd 900 --pretty
```

4. 核对最终命令仅有上述一对 pflash。启动 VM，打开控制台，确认出现 MoeRain 画面；修改一项设置，关机再开机确认变量保存。配置界面中的 SeaBIOS 是为了避免自动加载 PVE 自带 OVMF，实际 UEFI 代码由 pflash 提供。
5. 若启动失败，在 VM 停止后执行 `qm set 900 --delete args`，恢复测试前的 BIOS 配置。此命令会删除整个 `args` 字段，所以只适用于原先没有该字段的示例 VM。

自定义路径下的变量文件不属于 PVE 托管的 EFI Disk，需要单独备份；迁移、克隆或 HA 切换时也要处理节点路径和变量副本。上述 `qm` 示例未在真实 PVE 节点验证，已验证的是 QEMU Q35 双 pflash 引导。
