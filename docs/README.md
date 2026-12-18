# MoeRain 使用手册

[返回项目首页](../README.md) · [GitHub Releases](https://github.com/EastCation/moerain-ovmf/releases)

| 我想做什么？ | 阅读顺序 |
| --- | --- |
| 不动硬盘，先看固件能否启动 | [下载、校验和 QEMU 试运行](quick-start.md) |
| 在 X201i 或其他传统 BIOS 电脑上使用 | [选择安装方案、写入空盘和规划多系统](duet-install.md) → [操作固件](usage.md) |
| 机器已经能进入 MoeRain，想更新版本 | [备份、替换文件和回退](duet-update.md) |
| 启动 U 盘、EFI 文件、Shell 或 iPXE | [按键和启动方法](usage.md) |
| 使用 PVE、KVM 或 QEMU 的原生 UEFI | [OVMF 配置与变量保存](ovmf.md) |
| 在 QEMU 上运行 ARM64 固件，或在 RV64Emu 上运行 RISC-V 固件 | [ARM64 与 RV64 虚拟机固件](ovmf.md) |
| 只要现代品牌启动画面 | [Modern 单屏版构建](build.md#modern-单屏版) |
| 换上自己的 Logo、改启动文字与等待时间 | [客制化固件实战](custom-firmware.md) |
| 编译当前分支或修改中文界面 | [Windows 构建指南](build.md) |
| 开机黑屏、设备丢失、无法保存设置 | [按启动阶段排查](troubleshooting.md) |

本文以 `duet-x201i` 分支为准。示例中的发布文件名来自 [v0.5.0](https://github.com/EastCation/moerain-ovmf/releases/tag/duet-x201i-v0.5.0)，自行构建的文件名略有差异。
