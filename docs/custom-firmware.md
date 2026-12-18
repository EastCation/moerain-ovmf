---
title: 从零客制化 MoeRain EFI 固件：Logo、启动屏幕、DUET 与 OVMF
date: 2026-12-18 11:54:00
categories:
  - 固件开发
tags:
  - 教程
  - QEMU
  - EDK II
  - UEFI
  - DUET
  - OVMF
  - ThinkPad
---

这次我们把一张透明背景的 PNG 做成开机 Logo，先在 QEMU 里按 F2 进入中文设置，再把验证过的固件用到 ThinkPad X201i 或虚拟机上。只想试试换图效果，做到第六节就可以了。

项目地址：<https://github.com/EastCation/moerain-ovmf>

MoeRain 基于 TianoCore EDK II。DUET 通过磁盘启动给传统 BIOS 机器提供 UEFI 环境，OVMF 则面向虚拟机。两者共用启动画面、中文设置界面和部分驱动，但生成的镜像用途不同。

<!-- more -->

![Modern 版在 QEMU 中的实际画面：1280×800 黑底居中 Logo](images/modern-logo.png)

## 一、先分清自己需要什么

| 目标 | 适用环境 | 构建命令 |
| --- | --- | --- |
| DUET 经典双屏 | X201i 等 Legacy BIOS 电脑 | `build.bat DUET` |
| DUET Modern | 单屏 Logo 的传统电脑 | `build.bat DUET modern` |
| PVE 经典版 | KVM、Proxmox VE | `build.bat PVE` |
| PVE Modern | 单屏虚拟机固件 | `build.bat PVE modern` |
| 普通 OVMF 经典版 | QEMU 虚拟机 | `build.bat RELEASE` |
| 普通 OVMF Modern | QEMU 虚拟机 | `build.bat RELEASE modern` |

DUET 的链路是 Legacy BIOS → MBR → FAT16 PBR → `EFILDR16` → UEFI → EFI 系统引导器。它不需要刷写主板 BIOS。`.fd` 是虚拟机固件，不要写入真实主板；`.img` 是包含分区表的整盘镜像，不要直接覆盖已有数据的 SSD。

## 二、准备构建环境

以下示例基于 Windows x64、Visual Studio 2026、EDK II 的 VS2026 工具链。安装 C++ 桌面开发工具、Windows SDK、Git、Python 3.10 以上、NASM、ACPICA iasl 和 QEMU。

建议把源码放在较短且没有空格的路径，例如 `C:\src\moerain`。

```bat
git clone -b duet-x201i https://github.com/EastCation/moerain-ovmf.git moerain
cd moerain
git switch -c my-firmware duet-x201i-v0.4.1
git submodule update --init
python --version
where nasm
where iasl
```

第一次运行构建脚本会检查 Python 依赖及 BaseTools，缺少依赖时需要联网。PowerShell 中把 `build.bat` 写成 `.\build.bat`。

## 三、制作自己的单屏 Logo

Modern 版读取仓库根目录中的 `Assets/Firmware Logo.ppm`。输入图片需要满足：

- 1280×720 像素，RGB，黑色背景；
- 二进制 PPM，P6 格式，每个通道 8 位；
- 含黑色在内不超过 256 种颜色；
- 建议使用简洁的单色或双色设计，避免大面积噪点、照片和复杂渐变。

可以用 Pillow 将 PNG 转成符合要求的 PPM。先安装 Pillow：

```bat
python -m pip install Pillow
```

将下面内容保存成仓库根目录的 `make_logo.py`，把自己的图片命名为 `my-logo.png`。脚本会覆盖 `Assets/Firmware Logo.ppm`，如果已经改过这张图，请先备份。`thumbnail` 只缩小、不放大；原图很小时，请先从设计稿导出更大的 PNG。

```python
from PIL import Image

logo = Image.open('my-logo.png').convert('RGBA')
logo.thumbnail((940, 300), Image.Resampling.LANCZOS)
canvas = Image.new('RGB', (1280, 720), 'black')
position = ((1280 - logo.width) // 2, (720 - logo.height) // 2)
canvas.paste(logo, position, logo)
image = canvas.quantize(colors=256, dither=Image.Dither.NONE)
colors = image.getpalette()
black = image.getpixel((0, 0)) * 3  # 左上角必定是画布背景
colors[black:black + 3] = [0, 0, 0]
image.putpalette(colors)
canvas = image.convert('RGB')
canvas.save('Assets/Firmware Logo.ppm')
```

```bat
python make_logo.py
python MoeRainPkg\Tools\GenModernLogo.py
build.bat DUET modern
```

`GenModernLogo.py` 会裁掉对称黑边，把 RGB 图像转换成 GOP 调色板像素数据，再嵌入固件。运行时不依赖启动盘上的图片文件。

## 四、调整 Logo 大小和等待时间

打开 `MoeRainPkg/BootSplashDxe/MoeRainBootSplash.c`，找到：

```c
#define MOERAIN_MODERN_LOGO_SCALE_PERCENT  70
```

当前显示比例是 70%。在 1280×800 画面中，项目自带 Logo 的实际可见区域约为 653×209 像素。可改为 55、60 或 80，重新编译后对照 QEMU 截图选择效果。

Modern 版的等待时间位于：

```c
if (PollKey (4000, &ScanCode)) {
```

这里的单位是毫秒，4000 即约 4 秒。建议保留足够的按键时间。F2 或 Del 进入设置，Esc 打开启动菜单，其他按键可以跳过等待。

经典版的两屏由 `DrawAwardScreen()` 和 `DrawAmiScreen()` 绘制，硬件枚举来自 `MoeRainHardware.c`。需要修改第一屏文字时，注意中文宽字符占用两个终端列；新增汉字还要检查字库是否包含对应字形。

![经典版第一屏及 AHCI 磁盘列表](images/duet-post.png)

例如，只想改经典版第一屏的品牌名，可以在 `DrawAwardScreen()` 内找到包含 `MoeRain` 的输出语句，只替换字符串中的品牌名，保留 `%s`、`%u` 等格式符和参数。执行 `build.bat DUET`，再用第六节的 DUET 命令把镜像路径替换为 `Build/DuetPkgX64/RELEASE_VS2026/FV/MoeRain-Duet.img`。经典版在第一屏按 F2 / Del，第二屏按 Esc。

## 五、构建与输出位置

```bat
build.bat DUET modern
build.bat PVE modern
build.bat RELEASE modern
```

三个命令依次进行，不要同时对同一构建树执行多个编译任务。

| 目录 | 文件 |
| --- | --- |
| `Build/MoeRainModern/DUET/` | `EFILDR16`、`MOERAIN.FV`、`MoeRain-Duet.img` |
| `Build/MoeRainModern/PVE/` | `OVMF_CODE.fd`、`OVMF_VARS.fd`、`OVMF.fd` |
| `Build/MoeRainModern/OVMF/` | `OVMF.fd` |

经典版与 Modern 版使用独立输出目录。需要彻底重新编译时，在命令末尾加 `clean`，例如 `build.bat DUET modern clean`。

## 六、先在 QEMU 中试运行

测试 DUET 时使用 QEMU 自带的 SeaBIOS，磁盘镜像通过快照模式挂载：

```bat
qemu-system-x86_64 -machine q35 -m 512 -vga std -drive file=Build/MoeRainModern/DUET/MoeRain-Duet.img,format=raw,if=ide,snapshot=on
```

测试普通 Modern OVMF：

```bat
qemu-system-x86_64 -machine q35 -m 1024 -bios Build/MoeRainModern/OVMF/OVMF.fd
```

测试 PVE/KVM 分离式固件，第一次先复制变量模板：

```bat
if not exist vm01_VARS.fd copy Build\MoeRainModern\PVE\OVMF_VARS.fd vm01_VARS.fd
qemu-system-x86_64 -machine q35 -m 1024 ^
  -drive if=pflash,format=raw,unit=0,readonly=on,file=Build/MoeRainModern/PVE/OVMF_CODE.fd ^
  -drive if=pflash,format=raw,unit=1,file=vm01_VARS.fd
```

每台虚拟机使用独立的可写 VARS 副本，更新固件时保留已有变量盘。测试时检查 Logo 是否居中、文字是否清晰、设置与启动菜单能否打开，以及不按键时能否继续进入外部 EFI 程序。

以上命令没有挂载操作系统。想测试自动引导，可以在命令末尾追加 `-cdrom C:/iso/linux.iso`，换成自己的 x64 UEFI 启动镜像。点击 QEMU 窗口捕获键盘，按 Ctrl+Alt+G 释放。看到 Logo 后按 F2，再用方向键切到「启动」，就能看到下图的入口。

![中文设置中的启动管理器和启动维护管理器](images/duet-setup.png)

## 七、更新 X201i 上已有的 DUET

先备份 FAT16 启动分区中的 `EFILDR16`、`MOERAIN.FV` 和 `Efivar.bin`。将同一次构建的前两个文件成对复制到该分区根目录，保留原来的 `Efivar.bin`。无需重写 MBR、PBR 或格式化分区。

如果启动失败，用原来可启动的 PE 或 Linux 介质恢复备份的两个文件。第一次安装与文件升级是两种不同操作，空盘安装请参考项目的磁盘安装说明。

## 八、常见问题

### 改了图片，为什么还是原来的 Logo？

检查是否编译了 `modern` 目标，以及 QEMU 的实际固件路径。`Build/OvmfX64/RELEASE_VS2026/FV/OVMF.fd` 属于经典构建树。再次执行生成脚本，并在需要时运行 `build.bat DUET modern clean`。

### 图片符合尺寸，为什么打包失败？

DUET 的第一阶段加载器受物理地址 `0x90000` 处页表限制。构建日志中的 `Bytes available before page tables` 是剩余空间。彩色照片和复杂图案可能让压缩后的固件过大。优先减少颜色、图案复杂度和有效图像面积，不要直接提高打包上限。

### 中文显示为方框怎么办？

检查 `MoeRainPkg/Tools/GenWideFont.py` 所列的文本来源，并使用 GNU Unifont 17.0.01 的 hex 文件重新生成所需宽字形。DUET 的空间有限，只加入实际使用的汉字。

### 生成的 MOERAIN.FV 能否直接用 DUETEXTRAS.Fv 代替？

不能。最终的 `MOERAIN.FV` 是扩展固件卷加 4 字节 CRC32 校验，应使用 `MakeImage.py` 打包后的文件。

## 相关链接

- [MoeRain EFI Loader 源码](https://github.com/EastCation/moerain-ovmf)
- [Modern 单屏版 Release](https://github.com/EastCation/moerain-ovmf/releases/tag/duet-x201i-v0.4.1)
- [中文图文手册](https://github.com/EastCation/moerain-ovmf/tree/duet-x201i/docs)
- [DUET 空盘安装](https://github.com/EastCation/moerain-ovmf/blob/duet-x201i/docs/duet-install.md)
- [DUET 升级与回退](https://github.com/EastCation/moerain-ovmf/blob/duet-x201i/docs/duet-update.md)
