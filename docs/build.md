# 从源码构建

[手册目录](README.md) · [上游 EDK II 说明](../EDK2.rst) · [构建脚本](../build.bat)

## Windows x64 环境

本分支的 `build.bat` 使用 `VS2026` 工具链。安装 Visual Studio 2026 的 C++ 桌面开发工具和 Windows SDK、Git、Python 3.10+（含 pip）、NASM、ACPICA `iasl`。建议使用较短、无空格的工作路径，例如 `C:\src\moerain`。

在 **cmd.exe** 中执行：

```bat
git clone -b duet-x201i https://github.com/EastCation/moerain-ovmf.git moerain
cd moerain
git submodule update --init
python --version
where nasm
where iasl
```

如需指定工具位置，可设置 `NASM_PREFIX`、`IASL_PATH` 为相应可执行文件所在目录，`PYTHON_COMMAND` 为 Python 命令。脚本会检查 Python 依赖、BaseTools 和 EDK II 环境。首次构建需要联网获取子模块和缺少的依赖。

## 选择构建目标

在仓库根目录按需执行一条命令。各目标共用构建环境，请依次运行。PowerShell 中请写成 `.\build.bat DUET` 等形式。

| 命令 | 结果 |
| --- | --- |
| `build.bat DUET` | `Build\DuetPkgX64\RELEASE_VS2026\FV\` 中的 `MoeRain-Duet.img`、`EFILDR16`、`MOERAIN.FV` |
| `build.bat PVE` | `Build\MoeRain\` 中的 `OVMF.fd`、`OVMF_CODE.fd`、`OVMF_VARS.fd` |
| `build.bat RELEASE` | 普通 OVMF RELEASE，复制到根目录 `OVMF.fd` |
| `build.bat` | 普通 OVMF DEBUG，复制到根目录 `OVMF.fd` |

`build.bat DUET clean` 或 `build.bat PVE clean` 会先删除对应的构建树再编译。普通 OVMF 和 PVE 共用 `Build\OvmfX64`，也都会覆盖根目录的 `OVMF.fd`。持久化测试应把镜像和变量盘复制到构建树外。

## Modern 单屏版

保留 `Assets\Firmware Logo.ppm` 在仓库根目录下的原位置。第二个参数 `modern` 启用独立构建目录，不指定时仍生成经典双屏版。需要全量重编时在命令末尾加 `clean`。

| 命令 | Modern 产物目录 |
| --- | --- |
| `build.bat DUET modern` | `Build\MoeRainModern\DUET\`（`EFILDR16`、`MOERAIN.FV`、`MoeRain-Duet.img`） |
| `build.bat PVE modern` | `Build\MoeRainModern\PVE\`（合并及分离式固件） |
| `build.bat RELEASE modern` | `Build\MoeRainModern\OVMF\`（普通 `OVMF.fd`） |

Logo 显示约 4 秒。此时按 **F2 / Del** 进入设置，按 **Esc** 进入启动菜单，按其他键跳过等待。Modern 版仍使用同一套启动链和变量存储；已有 DUET 的机器按[升级指南](duet-update.md)成对替换文件即可切换版本。

![Modern 单屏版：缩小后的黑底品牌 Logo，尺寸略大于 Tianocore 默认 Logo](images/modern-logo.png)

[GenModernLogo.py](../MoeRainPkg/Tools/GenModernLogo.py) 使用 Python 标准库将黑底的 1280×720 P6 图片转换为调色板数据（含黑色最多 256 色）。图片在构建时嵌入固件，无需复制到启动盘。

## ThinkPad X201i 专用 DUET

运行 `build.bat DUET thinkpad`。构建脚本从 `Assets\ThinkPad.ppm`（1195×444，P6）提取图案，缩小后嵌入独立的 `Build\DuetPkgX64ThinkPad` 构建树。成品位于 `Build\MoeRainThinkPad\DUET\`。

| 文件 | 用法 |
| --- | --- |
| `MoeRain-Duet.img` | [首次安装](duet-install.md)：33 MiB 整盘镜像，限可清空的磁盘 |
| `EFILDR16` 和 `MOERAIN.FV` | [升级](duet-update.md)：成对替换已有 DUET 的 FAT16 根目录文件，保留 `Efivar.bin` |

原厂 Lenovo BIOS 先启动磁盘，再由 MBR → FAT16 PBR → `EFILDR16` 加载 x64 UEFI。等待屏幕下方出现 **MoeRain DUET** 后按 **F1 / F2 / Del** 进入固件设置，或 **F12 / Esc** 打开一次性 EFI 启动菜单。约 4 秒不按键则继续正常启动。原厂开机阶段按 F1、F12 仍由 Lenovo BIOS 处理。

![ThinkPad DUET 启动画面（QEMU）](images/thinkpad-duet.png)

## ARM64 与 RISC-V RV64 虚拟平台

ARM64（QEMU `virt`）和 RISC-V RV64（RV64Emu）使用 `CLANGDWARF` 与 Linux 版 BaseTools 编译，Windows 的 `build.bat`（VS2026）不包含这两个架构。已验证环境为 WSL2 中的 RHEL 10：clang 22.1.8、lld、llvm、acpica-tools、nasm、libuuid-devel 和 Python 3.12；请先按 EDK II Linux 环境准备 Python 依赖和 BaseTools。

在仓库根目录执行：

```bash
python3 -m pip install -r pip-requirements.txt
bash build-virt.sh RV64
bash build-virt.sh ARM64
```

`build-virt.sh` 会先生成 Modern Logo 数据，再以 `-D MOERAIN_VIRT=TRUE` 分别构建 `RiscVVirtQemu.dsc` 和 `ArmVirtQemu.dsc`，并把产物补齐到 pflash bank 大小：

| 命令 | 产物 |
| --- | --- |
| `bash build-virt.sh RV64` | `Build/MoeRainModern/RV64/OVMF_CODE.fd`、`OVMF_VARS.fd`（各 32 MiB） |
| `bash build-virt.sh ARM64` | `Build/MoeRainModern/ARM64/OVMF_CODE.fd`、`OVMF_VARS.fd`（各 64 MiB） |

需要手动调用 EDK II 构建时，可执行：

```bash
source edksetup.sh BaseTools
python3 MoeRainPkg/Tools/GenModernLogo.py
build -a RISCV64 -t CLANGDWARF -b RELEASE -p OvmfPkg/RiscVVirt/RiscVVirtQemu.dsc -D MOERAIN_VIRT=TRUE
build -a AARCH64 -t CLANGDWARF -b RELEASE -p ArmVirtPkg/ArmVirtQemu.dsc -D MOERAIN_VIRT=TRUE
```

`-D MOERAIN_VIRT=TRUE` 只在这两个平台的构建中启用 `MoeRainPkg/Virt.dsc.inc` 与 `VirtSplash.inf`，不影响上游默认构建或 x86 的 `build.bat` 产物。两个平台共用 `MoeRainBootSplash.c` 的 Modern 单屏 Logo、F2 / Del 设置入口、Esc 启动菜单和中文启动项标签；启动顺序由平台 Boot Manager 设置后触发 Logo。

## DUET 打包与试运行

[MakeImage.py](../DuetPkg/MakeImage.py) 自动生成测试整盘镜像。`EFILDR16` 受启动阶段固定页表位置限制，日志中的 `Bytes available before page tables` 表示剩余空间。如果报 `EFILDR overlaps the page tables`，请缩小基础卷或将可选模块移到扩展卷，不要只修改打包上限。`MOERAIN.FV` 是 3 MiB 扩展卷加 4 字节 CRC32，应使用打包后的文件，不要直接改名 `DUETEXTRAS.Fv`。

```bat
qemu-system-x86_64 -machine q35 -m 512 -vga std -drive file=Build/DuetPkgX64/RELEASE_VS2026/FV/MoeRain-Duet.img,format=raw,if=ide,snapshot=on
```

移除 `-machine q35` 可对照传统 IDE 画面。确认设置和启动菜单正常后，再按[首次安装](duet-install.md)或[升级](duet-update.md)操作。

## iPXE 和中文字库

- PVE 构建需要仓库中的 `USTC iPXE\esp.img`。DUET 检测到文件时将它加入扩展卷。引导脚本在镜像内，仅修改外面的 `autoexec.ipxe` 不会改变内嵌脚本。
- 现有字库已随源码提供。新增汉字时，在 [GenWideFont.py](../MoeRainPkg/Tools/GenWideFont.py) 中登记文本来源，用 GNU Unifont 17.0.01 的 `.hex` 文件重新生成后再构建：

```bat
python MoeRainPkg\Tools\GenWideFont.py C:\fonts\unifont.hex
```
