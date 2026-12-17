# MoeRain DUET X64 测试镜像

完整说明见[中文使用手册](../docs/README.md)：[首次写入空盘](../docs/duet-install.md) · [升级已有 SSD](../docs/duet-update.md) · [固件操作](../docs/usage.md) · [故障排查](../docs/troubleshooting.md)。

在仓库根目录使用 VS2026 和现有 EDK II 构建环境：

```bat
build.bat DUET
qemu-system-x86_64 -m 512 -vga std -drive file=Build/DuetPkgX64/RELEASE_VS2026/FV/MoeRain-Duet.img,format=raw,if=ide,snapshot=on
```

使用 QEMU 默认的 SeaBIOS。`build.bat DUET clean` 可清理 DUET 构建目录后重新编译。每次打包都会重新创建测试镜像；要保留设置，请先复制镜像，再对副本去掉 `snapshot=on` 测试。

`MakeImage.py` 将 `EfiLoader.efi`、压缩后的 DxeIpl、DxeCore 和 FV 封装成 `EFILDR16`，并生成 33 MiB 的整盘镜像。启动顺序为 MBR → 活动 FAT16 分区的 PBR → `EFILDR16` → DXE/BDS。构建脚本只写入文件，镜像包含分区表，不能直接覆盖现有 Win7 PE U 盘或写入单个分区。

第一屏按 F2 或 Del 进入设置，第二屏按 Esc 进入启动菜单。测试外部启动时，可在另一个 FAT 卷上放置 `EFI\BOOT\BOOTX64.EFI`。

升级已安装的 SSD：先备份，再把 `Build/DuetPkgX64/RELEASE_VS2026/FV/` 中配套的 `EFILDR16` 和 `MOERAIN.FV` 复制到原 FAT16 分区根目录。保留 `Efivar.bin`。不要把整盘镜像写到已安装系统的 SSD。`MOERAIN.FV` 是带 CRC32 的扩展卷，包含平台设置、驱动健康管理、内存盘、UDF、xHCI、NVMe、SCSI 和 Shell。缺失或校验失败时仅加载基础固件。扩展驱动依赖基础固件先读到 FAT16 分区。

仓库根目录存在 `USTC iPXE/esp.img` 时，DUET 会将其加入扩展卷。`build.bat PVE` 则要求此文件并将它内置到 OVMF。第二屏按 Esc，选择 `USTC iPXE Network Boot`，从内存盘运行镜像中的 `EFI\BOOT\BOOTX64.EFI` 和 `autoexec.ipxe`。修改镜像外的同名脚本不会改变启动行为。

PVE/KVM 构建输出到 `Build/MoeRain/`。`OVMF.fd` 为合并镜像；分离模式下将 `OVMF_CODE.fd` 作为只读 pflash，每台虚拟机各自复制一份 `OVMF_VARS.fd` 作为可写 pflash。升级时保留虚拟机原有的同布局变量盘。

此版本针对 X64、传统 BIOS、VBE、PS/2 和 IDE/AHCI。旧版 `CreateBootDisk.bat` 和 `PostBuild.*` 不属于此构建流程。X201i 实机验证前请备份数据，并另备 Linux Mint Live 救援介质。
