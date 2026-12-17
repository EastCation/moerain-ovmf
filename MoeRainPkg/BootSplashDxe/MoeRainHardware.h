/** @file
  Hardware inventory used by the MoeRain boot splash driver.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Uefi.h>

#define MOERAIN_VENDOR              L"MoeRain Software Developments"
#define MOERAIN_PRODUCT             L"MoeRain EFI Loader"
#define MOERAIN_VERSION             L"v1.0"

#define MOERAIN_MAX_PCI_DEVICES  64
#define MOERAIN_MAX_IDE_DEVICES  32
#define MOERAIN_MAX_AHCI         8
#define MOERAIN_MAX_DIMMS        16

typedef struct {
  UINT16    VendorId;
  UINT16    DeviceId;
  UINT8     Bus;
  UINT8     Device;
  UINT8     Function;
  UINT8     BaseClass;
  UINT8     SubClass;
  UINT8     ProgIf;
  UINT8     Irq;
} MOERAIN_PCI_DEVICE;

typedef struct {
  BOOLEAN    Present;
  BOOLEAN    Atapi;
  UINT8      Controller; // Zero for legacy IDE, one-based index for AHCI.
  UINT8      Channel;
  UINT8      Device;
  CHAR16     Model[41];
  UINT64     Sectors;
  UINT64     SizeMb;
  BOOLEAN    Lba;
  BOOLEAN    Lba48;
  BOOLEAN    Dma;
  BOOLEAN    Bit32;
  UINT8      PioMode;
  UINT8      MultiSector;
} MOERAIN_IDE_DEVICE;

typedef struct {
  CHAR16                CpuBrand[64];
  CHAR16                CpuShort[32];
  UINT32                CpuMhz;
  UINT16                CpuCores;
  UINT64                TotalMemoryBytes;
  UINT32                TotalMemoryKb;
  UINT32                ExtendedMemoryKb;
  UINT16                DimmCount;
  UINT32                DimmMb[MOERAIN_MAX_DIMMS];

  CHAR16                BiosVendor[64];
  CHAR16                BiosVersion[64];
  CHAR16                BiosDate[16];

  BOOLEAN               FloppyPresent;
  CHAR16                SerialPorts[64];
  CHAR16                ParallelPorts[64];
  UINTN                 SerialCount;

  MOERAIN_IDE_DEVICE    Ide[MOERAIN_MAX_IDE_DEVICES];
  UINTN                 IdeCount;
  BOOLEAN               HasIde;
  UINTN                 AhciCount;
  EFI_HANDLE            AhciHandle[MOERAIN_MAX_AHCI];
  UINT32                PortsImplemented[MOERAIN_MAX_AHCI];

  MOERAIN_PCI_DEVICE    Pci[MOERAIN_MAX_PCI_DEVICES];
  UINTN                 PciCount;
} MOERAIN_HARDWARE_INFO;

VOID
MoeRainCollectHardware (
  OUT MOERAIN_HARDWARE_INFO  *Info
  );
