# 更新或回退已安装的 DUET

[手册目录](README.md) · [首次安装](duet-install.md) · [下载与校验](quick-start.md)

适用于已通过本项目的 MBR → FAT16 PBR → `EFILDR16` 启动的磁盘。**不写整盘镜像，不改分区表，也不重新格式化。**

Modern 版和经典版使用相同的 `EFILDR16` / `MOERAIN.FV` 文件名。切换版本时只需按本页替换同一对文件；建议先备份当前版本，以便回退。

## 升级步骤

![下载文件去掉 -X201i 后缀后覆盖 FAT16 根目录中的同名文件，保留 Efivar.bin](images/duet-upgrade.png)

1. 下载并校验同一版本的两个文件，或取自同一次本地构建的 `Build/DuetPkgX64/RELEASE_VS2026/FV/`。不要把 `.img` 或 OVMF 的 `.fd` 放到这个分区。
2. 从其他系统或 Live 介质启动，按磁盘型号、容量和现有 `EFILDR16` 确认 DUET 的 FAT16 分区。不要误选操作系统的 FAT32 EFI 系统分区。
3. 将 FAT16 根目录已有文件，包括 `Efivar.bin`（若有），备份到**另一块盘**，标明版本。备份用于回退，正常升级时保留原变量文件。
4. 用下表中的目标名覆盖或添加两个文件。Windows 请先打开「显示文件扩展名」。`EFILDR16` 没有扩展名。

| v0.3.0 下载文件 | FAT16 根目录目标名 | 用途 |
| --- | --- | --- |
| `EFILDR16-X201i` | `EFILDR16` | 基础加载程序与固件 |
| `MOERAIN.FV-X201i` | `MOERAIN.FV` | 带 CRC32 的扩展卷，包含 Shell、平台配置和可选驱动等 |

例如，已确认 Windows 将 DUET 分区挂载为 `R:`，且已经完成备份，在下载目录的 PowerShell 中执行：

```powershell
Get-ChildItem R:\ -Force
```

确认已有 `R:\EFILDR16` 后执行：

```powershell
Copy-Item .\MOERAIN.FV-X201i R:\MOERAIN.FV -Force
Copy-Item .\EFILDR16-X201i R:\EFILDR16 -Force
Get-FileHash R:\EFILDR16,R:\MOERAIN.FV -Algorithm SHA256 | Format-List
```

5. 将写入后的哈希与下载时的对应文件逐个比较。安全卸载并重新启动。按 **F2** 检查设置，再通过 **Esc** 确认内置 Shell 和原有系统启动项可用。

## 回退

从救援介质启动，挂载原 FAT16 分区，恢复升级前备份的固件文件组合。若旧版没有 `MOERAIN.FV`，将新卷移到备份盘。只有确认变量损坏或需要恢复旧设置时，才在另存当前 `Efivar.bin` 后还原同机备份。不要复制另一台机器的变量文件。

如果整个分区已经消失或系统找不到 MBR，替换文件不能恢复分区表。请按[故障排查](troubleshooting.md)先检查磁盘布局。
