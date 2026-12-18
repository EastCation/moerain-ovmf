# 下载、校验和试运行

[手册目录](README.md) · [安装 DUET](duet-install.md) · [使用 OVMF](ovmf.md)

## 1. 下载

打开 [v0.5.0 发布页](https://github.com/EastCation/moerain-ovmf/releases/tag/duet-x201i-v0.5.0)，展开 **Assets**，下载 `SHA256SUMS.txt` 和对应文件。`Source code` 压缩包是源码。

- 试运行或首次安装 DUET：只需 `MoeRain-Duet-X201i.img`，其中已经包含两个固件文件。
- [更新现有 DUET](duet-update.md)：下载同一版本的 `EFILDR16-X201i`、`MOERAIN.FV-X201i`。
- [虚拟机原生 UEFI](ovmf.md)：x86-64 下载 `OVMF_CODE.fd` 和 `OVMF_VARS.fd`（Modern 版为带 `-modern` 后缀的文件）。
- ARM64 QEMU：下载 `MoeRain-OVMF-ARM64-CODE.fd` 和 `MoeRain-OVMF-ARM64-VARS.fd`。
- RISC-V RV64Emu：下载 `MoeRain-OVMF-RV64-CODE.fd` 和 `MoeRain-OVMF-RV64-VARS.fd`。

## 2. 核对 SHA-256

在下载目录打开终端。**先校验，再改名**。例如在 Windows PowerShell 中：

```powershell
Get-FileHash .\MoeRain-Duet-X201i.img -Algorithm SHA256 | Format-List
Get-Content .\SHA256SUMS.txt
```

逐个核对文件名和完整哈希值。Linux 可用以下命令只检查当前目录已下载的文件，确认每个待用文件都显示 `OK`：

```bash
sha256sum --check --ignore-missing SHA256SUMS.txt
```

校验不符时重新下载。自行编译的产物与已发布文件的哈希通常不同。

## 3. 用 QEMU 启动 DUET

安装 QEMU x86 系统模拟器，在镜像目录执行：

```sh
qemu-system-x86_64 -m 512 -vga std -drive file=MoeRain-Duet-X201i.img,format=raw,if=ide,snapshot=on
```

使用 QEMU 默认的 SeaBIOS，不额外挂载 OVMF。要测试 AHCI，在命令中加入 `-machine q35`。v0.3.0 的第一屏会按控制器类型显示磁盘。

看到 MoeRain 画面后，点击虚拟机窗口捕获键盘，第一屏按 **F2** 进入设置，或等第二屏按 **Esc** 进入启动菜单。镜像没有附带操作系统，未找到系统时可选择内置 EFI Shell。按 **Ctrl+Alt+G** 释放 QEMU 默认图形窗口的键盘捕获。

| 第一屏：按 F2 / Del | 第二屏：按 Esc |
| --- | --- |
| ![Q35 第一屏，黄色文字提示进入 SETUP](images/duet-post.png) | ![i440fx 第二屏，硬件汇总下方提示进入启动菜单](images/duet-ami.png) |

两张截图分别来自不同的 QEMU 机型，设备名称和端口数量可能与本机不同。进入菜单后可对照[启动项图解](usage.md)。

`snapshot=on` 会丢弃本次写入。要验证设置能否保存，请复制 `.img`，将命令中的文件名换成副本并去掉 `,snapshot=on`，修改设置后重新启动同一副本。
