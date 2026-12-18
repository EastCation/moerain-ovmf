# MoeRain EFI Loader

基于 [TianoCore EDK II](https://github.com/tianocore/edk2) 的中文 x64、ARM64 与 RISC-V UEFI 固件。**DUET** 让 ThinkPad X201i 等传统 BIOS 电脑从磁盘进入 UEFI；**OVMF** 为 QEMU、KVM、Proxmox VE、ARM64 QEMU 和 RV64Emu 虚拟机提供 UEFI 环境。

[下载 v0.5.0](https://github.com/EastCation/moerain-ovmf/releases/tag/duet-x201i-v0.5.0) · [使用手册](docs/README.md) · [从源码构建](docs/build.md)

[Modern 单屏版](https://github.com/EastCation/moerain-ovmf/releases/tag/duet-x201i-v0.4.1)只显示 `Assets/Firmware Logo.ppm` 中缩小后的品牌启动画面，不显示传统双屏硬件检测信息；ARM64 与 RV64 固件从 v0.5.0 起也默认使用这一启动画面。构建方法见[单屏版说明](docs/build.md#modern-单屏版)和 [ARM64 / RV64 构建](docs/build.md#arm64-与-risc-v-rv64-虚拟平台)。

**v0.3.0 修复了 DUET 在操作系统切换虚拟地址后访问 UEFI 变量时的页错误。** 此前 Windows PE 转圈后出现 KMODE 蓝屏的 X201i 已实测恢复启动。已有 DUET 的用户请按[文件升级指南](docs/duet-update.md)更新。

## 我应该下载哪个文件？

| 使用场景 | 文件 | 操作指南 |
| --- | --- | --- |
| 想先体验 DUET，或准备一块空盘 | `MoeRain-Duet-X201i.img` | [QEMU 试运行](docs/quick-start.md) · [写入空盘](docs/duet-install.md) |
| SSD 上已安装本项目的 DUET | `EFILDR16-X201i` 和 `MOERAIN.FV-X201i` | [改名、升级与回退](docs/duet-update.md) |
| QEMU / KVM / PVE 虚拟机 | `OVMF_CODE.fd` 和 `OVMF_VARS.fd`，或合并版 `OVMF.fd`；Modern 版文件名带 `-modern` | [虚拟机配置](docs/ovmf.md) |
| ARM64 QEMU 虚拟机 | `MoeRain-OVMF-ARM64-CODE.fd` 和 `MoeRain-OVMF-ARM64-VARS.fd` | [ARM64 运行方法](docs/ovmf.md) |
| RV64Emu（RISC-V） | `MoeRain-OVMF-RV64-CODE.fd` 和 `MoeRain-OVMF-RV64-VARS.fd` | [RV64Emu 运行方法](docs/ovmf.md) |

> **DUET 不需要刷写主板 BIOS。** `.img` 包含 MBR 分区表，写入整盘会覆盖原分区布局。已有系统或数据的磁盘请先看[安装方案](docs/duet-install.md)。`.fd` 是虚拟机固件，不能刷入 X201i。

## 启动与设置

传统 BIOS → 磁盘 MBR → 活动 FAT16 分区 → `EFILDR16` → MoeRain UEFI → 系统的 EFI 引导程序。

- 第一屏按 **F2 / Del** 进入设置，第二屏按 **Esc** 选择本次启动设备。不按键则按启动顺序继续。
- 默认简体中文，使用 GNU Unifont 宽字形。DUET 默认设置分辨率为 1280×800。
- 提供设备管理、启动维护、内置 EFI Shell 和中国科大 iPXE 网络启动入口。
- v0.3.0 支持按 AHCI 端口枚举磁盘、传统 IDE 主从盘显示和蓝灰色分页设置界面。下图为 QEMU 实测画面。

| 第一屏：AHCI 端口 | 固件设置：启动页 |
| --- | --- |
| ![AHCI 六端口，0 和 4 接入磁盘](docs/images/duet-post.png) | ![MoeRain 设置界面中的启动管理器和启动维护管理器](docs/images/duet-setup.png) |

## 兼容性与源码

X201i 实机已通过 DUET 以 EFI 模式启动 Linux Mint Live 和 Windows PE。项目也在 QEMU 的 i440fx/PIIX、Q35/AHCI、OVMF pflash、ARM64 QEMU `virt` 和 RV64Emu 环境下做过测试。其他机器的 BIOS 磁盘访问、显卡 VBE 模式和存储驱动支持可能不同。

| 目录 | 内容 |
| --- | --- |
| [MoeRainPkg](MoeRainPkg/) | POST 画面、硬件枚举、iPXE 启动器、字库生成工具、虚拟平台共用配置 |
| [DuetPkg](DuetPkg/) | 传统 BIOS 引导链、变量存储和镜像打包 |
| [OvmfPkg](OvmfPkg/) | x86-64 OVMF、RISC-V RV64 和 PVE 构建配置 |
| [ArmVirtPkg](ArmVirtPkg/) | ARM64 QEMU `virt` 平台配置 |
| [MdeModulePkg](MdeModulePkg/) | 固件设置、显示引擎、启动管理和控制台 |

上游开发说明见 [EDK II 原始 README](EDK2.rst)。许可信息见 [License.txt](License.txt) 和各组件的许可证；字形来源及嵌入说明见 [GenWideFont.py](MoeRainPkg/Tools/GenWideFont.py)。
