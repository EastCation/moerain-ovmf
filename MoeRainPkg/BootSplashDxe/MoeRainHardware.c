/** @file
  Collect real hardware information for the MoeRain boot splash.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "MoeRainHardware.h"

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

#include <Protocol/BlockIo.h>
#include <Protocol/DiskInfo.h>
#include <Protocol/PciIo.h>
#include <Protocol/SerialIo.h>
#include <Protocol/Smbios.h>

#include <IndustryStandard/Atapi.h>
#include <IndustryStandard/Pci.h>
#include <IndustryStandard/SmBios.h>

#define MOERAIN_PCI_CLASS_MASS_STORAGE  0x01

STATIC
BOOLEAN
SmbiosFieldValid (
  IN EFI_SMBIOS_TABLE_HEADER  *Record,
  IN UINTN                    Offset,
  IN UINTN                    Size
  )
{
  return (BOOLEAN)((UINTN)Record->Length >= (Offset + Size));
}

STATIC
CHAR8 *
SmbiosGetString (
  IN EFI_SMBIOS_TABLE_HEADER  *Record,
  IN UINT8                    StringNumber
  )
{
  CHAR8  *String;

  if (StringNumber == 0) {
    return NULL;
  }

  String = (CHAR8 *)((UINT8 *)Record + Record->Length);
  while (--StringNumber != 0) {
    while (*String != 0) {
      String++;
    }

    String++;
    if (*String == 0) {
      return NULL;
    }
  }

  return (*String == 0) ? NULL : String;
}

STATIC
VOID
SmbiosStringToUnicode (
  IN  EFI_SMBIOS_TABLE_HEADER  *Record,
  IN  UINT8                    StringNumber,
  OUT CHAR16                   *Destination,
  IN  UINTN                    DestinationChars
  )
{
  CHAR8  *String;

  if ((Destination == NULL) || (DestinationChars == 0)) {
    return;
  }

  Destination[0] = 0;
  String         = SmbiosGetString (Record, StringNumber);
  if (String != NULL) {
    AsciiStrToUnicodeStrS (String, Destination, DestinationChars);
  }
}

STATIC
VOID
TrimTrailingSpaces (
  IN OUT CHAR16  *String
  )
{
  UINTN  Length;

  if (String == NULL) {
    return;
  }

  Length = StrLen (String);
  while ((Length != 0) && (String[Length - 1] == L' ')) {
    String[--Length] = 0;
  }
}

STATIC
VOID
TrimLeadingSpaces (
  IN OUT CHAR16  *String
  )
{
  UINTN  Start;
  UINTN  Index;
  UINTN  Length;

  if (String == NULL) {
    return;
  }

  Length = StrLen (String);
  Start  = 0;
  while ((Start < Length) && (String[Start] == L' ')) {
    Start++;
  }

  if (Start == 0) {
    return;
  }

  for (Index = 0; Index <= Length - Start; Index++) {
    String[Index] = String[Index + Start];
  }
}

STATIC
VOID
GetCpuBrand (
  OUT CHAR16  *Brand,
  IN  UINTN   BrandChars
  )
{
  UINT32  Registers[4];
  UINTN   Index;
  CHAR8   Buffer[49];

  Brand[0] = 0;

  AsmCpuid (0x80000000, &Registers[0], &Registers[1], &Registers[2], &Registers[3]);
  if (Registers[0] < 0x80000004) {
    return;
  }

  for (Index = 0; Index < 3; Index++) {
    AsmCpuid (
      0x80000002 + (UINT32)Index,
      &Registers[0],
      &Registers[1],
      &Registers[2],
      &Registers[3]
      );
    CopyMem (&Buffer[Index * 16], Registers, 16);
  }

  Buffer[48] = 0;
  AsciiStrToUnicodeStrS (Buffer, Brand, BrandChars);
  TrimLeadingSpaces (Brand);
  TrimTrailingSpaces (Brand);
}

STATIC
VOID
GetCpuShortName (
  IN  CONST CHAR16  *Brand,
  OUT CHAR16        *ShortName,
  IN  UINTN         ShortNameChars
  )
{
  if (StrStr ((CHAR16 *)Brand, L"Xeon") != NULL) {
    StrCpyS (ShortName, ShortNameChars, L"Xeon");
  } else if (StrStr ((CHAR16 *)Brand, L"Pentium") != NULL) {
    if (StrStr ((CHAR16 *)Brand, L"III") != NULL) {
      StrCpyS (ShortName, ShortNameChars, L"Pentium III");
    } else {
      StrCpyS (ShortName, ShortNameChars, L"Pentium");
    }
  } else if (StrStr ((CHAR16 *)Brand, L"Celeron") != NULL) {
    StrCpyS (ShortName, ShortNameChars, L"Celeron");
  } else if (StrStr ((CHAR16 *)Brand, L"QEMU") != NULL) {
    StrCpyS (ShortName, ShortNameChars, L"QEMU Virtual CPU");
  } else if (StrStr ((CHAR16 *)Brand, L"Core(TM)") != NULL) {
    StrCpyS (ShortName, ShortNameChars, L"Core");
  } else if (Brand[0] != 0) {
    StrnCpyS (ShortName, ShortNameChars, Brand, ShortNameChars - 1);
  } else {
    StrCpyS (ShortName, ShortNameChars, L"Processor");
  }
}

STATIC
UINT64
GetMemoryFromMap (
  VOID
  )
{
  EFI_STATUS             Status;
  UINTN                  MemoryMapSize;
  UINTN                  MapKey;
  UINTN                  DescriptorSize;
  UINT32                 DescriptorVersion;
  EFI_MEMORY_DESCRIPTOR  *MemoryMap;
  UINT64                 Total;
  UINTN                  Offset;

  MemoryMapSize = 0;
  Status        = gBS->GetMemoryMap (
                         &MemoryMapSize,
                         NULL,
                         &MapKey,
                         &DescriptorSize,
                         &DescriptorVersion
                         );
  if (Status != EFI_BUFFER_TOO_SMALL) {
    return 0;
  }

  MemoryMapSize += 2 * DescriptorSize;
  MemoryMap      = AllocatePool (MemoryMapSize);
  if (MemoryMap == NULL) {
    return 0;
  }

  Status = gBS->GetMemoryMap (
                  &MemoryMapSize,
                  MemoryMap,
                  &MapKey,
                  &DescriptorSize,
                  &DescriptorVersion
                  );
  if (EFI_ERROR (Status)) {
    FreePool (MemoryMap);
    return 0;
  }

  Total = 0;
  for (Offset = 0; Offset < MemoryMapSize; Offset += DescriptorSize) {
    EFI_MEMORY_DESCRIPTOR  *Descriptor;

    Descriptor = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)MemoryMap + Offset);
    switch (Descriptor->Type) {
      case EfiConventionalMemory:
      case EfiLoaderCode:
      case EfiLoaderData:
      case EfiBootServicesCode:
      case EfiBootServicesData:
      case EfiRuntimeServicesCode:
      case EfiRuntimeServicesData:
      case EfiACPIReclaimMemory:
      case EfiACPIMemoryNVS:
      case EfiPersistentMemory:
        Total += (UINT64)Descriptor->NumberOfPages * 4096ULL;
        break;
      default:
        break;
    }
  }

  FreePool (MemoryMap);
  return Total;
}

STATIC
VOID
GetCurrentDateString (
  OUT CHAR16  *Date,
  IN  UINTN   DateChars
  )
{
  EFI_TIME  Time;

  if ((gRT != NULL) && !EFI_ERROR (gRT->GetTime (&Time, NULL))) {
    UnicodeSPrint (Date, DateChars, L"%02d/%02d/%02d", Time.Month, Time.Day, Time.Year % 100);
  } else {
    StrCpyS (Date, DateChars, L"01/01/00");
  }
}

STATIC
VOID
CollectSmbios (
  IN OUT MOERAIN_HARDWARE_INFO  *Info
  )
{
  EFI_STATUS               Status;
  EFI_SMBIOS_PROTOCOL      *Smbios;
  EFI_SMBIOS_HANDLE        Handle;
  EFI_SMBIOS_TABLE_HEADER  *Record;
  SMBIOS_TABLE_TYPE0       *Type0;
  SMBIOS_TABLE_TYPE4       *Type4;
  SMBIOS_TABLE_TYPE17      *Type17;
  UINT32                   SizeMb;

  Status = gBS->LocateProtocol (&gEfiSmbiosProtocolGuid, NULL, (VOID **)&Smbios);
  if (EFI_ERROR (Status)) {
    return;
  }

  Handle = SMBIOS_HANDLE_PI_RESERVED;
  while (!EFI_ERROR (Smbios->GetNext (Smbios, &Handle, NULL, &Record, NULL))) {
    switch (Record->Type) {
      case SMBIOS_TYPE_BIOS_INFORMATION:
        if (!SmbiosFieldValid (Record, OFFSET_OF (SMBIOS_TABLE_TYPE0, BiosReleaseDate), sizeof (UINT8))) {
          break;
        }

        Type0 = (SMBIOS_TABLE_TYPE0 *)Record;
        SmbiosStringToUnicode (Record, Type0->BiosReleaseDate, Info->BiosDate, ARRAY_SIZE (Info->BiosDate));
        break;

      case SMBIOS_TYPE_PROCESSOR_INFORMATION:
        if (!SmbiosFieldValid (Record, OFFSET_OF (SMBIOS_TABLE_TYPE4, CurrentSpeed), sizeof (UINT16))) {
          break;
        }

        Type4 = (SMBIOS_TABLE_TYPE4 *)Record;
        if (Type4->CurrentSpeed != 0) {
          Info->CpuMhz = Type4->CurrentSpeed;
        }

        if (SmbiosFieldValid (Record, OFFSET_OF (SMBIOS_TABLE_TYPE4, CoreCount), sizeof (UINT8))) {
          Info->CpuCores = Type4->CoreCount;
        }

        if (Info->CpuBrand[0] == 0) {
          SmbiosStringToUnicode (Record, Type4->ProcessorVersion, Info->CpuBrand, ARRAY_SIZE (Info->CpuBrand));
          TrimTrailingSpaces (Info->CpuBrand);
        }

        break;

      case SMBIOS_TYPE_MEMORY_DEVICE:
        if (!SmbiosFieldValid (Record, OFFSET_OF (SMBIOS_TABLE_TYPE17, Size), sizeof (UINT16))) {
          break;
        }

        Type17 = (SMBIOS_TABLE_TYPE17 *)Record;
        SizeMb = Type17->Size;
        if (SizeMb == 0x7FFF) {
          if (SmbiosFieldValid (Record, OFFSET_OF (SMBIOS_TABLE_TYPE17, ExtendedSize), sizeof (UINT32))) {
            SizeMb = Type17->ExtendedSize & 0x7FFFFFFF;
          } else {
            SizeMb = 0;
          }
        } else if (SizeMb == 0xFFFF) {
          SizeMb = 0;
        }

        if (SizeMb != 0) {
          Info->TotalMemoryBytes += (UINT64)SizeMb * 1024ULL * 1024ULL;
          if (Info->DimmCount < MOERAIN_MAX_DIMMS) {
            Info->DimmMb[Info->DimmCount++] = SizeMb;
          }
        }

        break;

      default:
        break;
    }
  }
}

STATIC
VOID
CollectCpuInfo (
  IN OUT MOERAIN_HARDWARE_INFO  *Info
  )
{
  UINT32  Registers[4];
  UINT32  MeasuredMhz;
  UINT64  TscStart;
  UINT64  TscEnd;

  GetCpuBrand (Info->CpuBrand, ARRAY_SIZE (Info->CpuBrand));
  if (Info->CpuBrand[0] == 0) {
    StrCpyS (Info->CpuBrand, ARRAY_SIZE (Info->CpuBrand), L"Processor");
  }

  GetCpuShortName (Info->CpuBrand, Info->CpuShort, ARRAY_SIZE (Info->CpuShort));

  if (Info->CpuMhz == 0) {
    AsmCpuid (0x16, &Registers[0], &Registers[1], &Registers[2], &Registers[3]);
    if (Registers[0] != 0) {
      Info->CpuMhz = Registers[0];
    }
  }

  if (Info->CpuMhz == 0) {
    TscStart = AsmReadTsc ();
    gBS->Stall (10000);
    TscEnd     = AsmReadTsc ();
    MeasuredMhz = (UINT32)((TscEnd - TscStart) / 10000ULL);
    if ((MeasuredMhz >= 100) && (MeasuredMhz <= 100000)) {
      Info->CpuMhz = MeasuredMhz;
    }
  }

  if (Info->CpuMhz == 0) {
    Info->CpuMhz = 800;
  }

  if (Info->CpuCores == 0) {
    Info->CpuCores = 1;
  }
}

STATIC
VOID
CollectPci (
  IN OUT MOERAIN_HARDWARE_INFO  *Info
  )
{
  EFI_STATUS           Status;
  EFI_HANDLE           *Handles;
  UINTN                HandleCount;
  UINTN                Index;
  EFI_PCI_IO_PROTOCOL  *PciIo;
  UINTN                Segment;
  UINTN                Bus;
  UINTN                Device;
  UINTN                Function;
  UINT16               VendorId;
  UINT16               DeviceId;
  UINT8                BaseClass;
  UINT8                SubClass;
  UINT8                ProgIf;
  UINT8                Irq;
  UINTN                Outer;
  UINTN                Inner;
  MOERAIN_PCI_DEVICE   Temp;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiPciIoProtocolGuid,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    return;
  }

  for (Index = 0; Index < HandleCount; Index++) {
    Status = gBS->OpenProtocol (
                    Handles[Index],
                    &gEfiPciIoProtocolGuid,
                    (VOID **)&PciIo,
                    gImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                    );
    if (EFI_ERROR (Status)) {
      continue;
    }

    if (EFI_ERROR (PciIo->GetLocation (PciIo, &Segment, &Bus, &Device, &Function))) {
      gBS->CloseProtocol (Handles[Index], &gEfiPciIoProtocolGuid, gImageHandle, NULL);
      continue;
    }

    VendorId = 0xFFFF;
    DeviceId = 0xFFFF;
    PciIo->Pci.Read (PciIo, EfiPciIoWidthUint16, 0x00, 1, &VendorId);
    PciIo->Pci.Read (PciIo, EfiPciIoWidthUint16, 0x02, 1, &DeviceId);

    BaseClass = 0;
    SubClass  = 0;
    ProgIf    = 0;
    PciIo->Pci.Read (PciIo, EfiPciIoWidthUint8, 0x0B, 1, &BaseClass);
    PciIo->Pci.Read (PciIo, EfiPciIoWidthUint8, 0x0A, 1, &SubClass);
    PciIo->Pci.Read (PciIo, EfiPciIoWidthUint8, 0x09, 1, &ProgIf);

    if (BaseClass == PCI_CLASS_MASS_STORAGE) {
      if (SubClass == PCI_CLASS_MASS_STORAGE_IDE) {
        Info->HasIde = TRUE;
      } else if ((SubClass == PCI_CLASS_MASS_STORAGE_SATADPA) &&
                 (ProgIf == PCI_IF_MASS_STORAGE_AHCI) && (Info->AhciCount < MOERAIN_MAX_AHCI)) {
        // AHCI ABAR (BAR5), PI at 0x0c. Unlike CAP.NP, PI preserves gaps.
        UINT32  Ports;

        Info->AhciHandle[Info->AhciCount] = Handles[Index];
        if (!EFI_ERROR (PciIo->Mem.Read (PciIo, EfiPciIoWidthUint32, 5, 0x0C, 1, &Ports))) {
          Info->PortsImplemented[Info->AhciCount] = Ports;
        }

        Info->AhciCount++;
      }
    }

    Irq = 0xFF;
    PciIo->Pci.Read (PciIo, EfiPciIoWidthUint8, 0x3C, 1, &Irq);

    gBS->CloseProtocol (Handles[Index], &gEfiPciIoProtocolGuid, gImageHandle, NULL);

    if (Info->PciCount >= MOERAIN_MAX_PCI_DEVICES) {
      continue;
    }

    Info->Pci[Info->PciCount].VendorId  = VendorId;
    Info->Pci[Info->PciCount].DeviceId  = DeviceId;
    Info->Pci[Info->PciCount].Bus       = (UINT8)Bus;
    Info->Pci[Info->PciCount].Device    = (UINT8)Device;
    Info->Pci[Info->PciCount].Function  = (UINT8)Function;
    Info->Pci[Info->PciCount].BaseClass = BaseClass;
    Info->Pci[Info->PciCount].SubClass  = SubClass;
    Info->Pci[Info->PciCount].ProgIf    = ProgIf;
    Info->Pci[Info->PciCount].Irq       = Irq;
    Info->PciCount++;
  }

  FreePool (Handles);

  for (Outer = 0; Outer < Info->PciCount; Outer++) {
    for (Inner = Outer + 1; Inner < Info->PciCount; Inner++) {
      if ( (Info->Pci[Inner].Bus < Info->Pci[Outer].Bus) ||
           ((Info->Pci[Inner].Bus == Info->Pci[Outer].Bus) &&
            (Info->Pci[Inner].Device < Info->Pci[Outer].Device)) ||
           ((Info->Pci[Inner].Bus == Info->Pci[Outer].Bus) &&
            (Info->Pci[Inner].Device == Info->Pci[Outer].Device) &&
            (Info->Pci[Inner].Function < Info->Pci[Outer].Function)))
      {
        Temp              = Info->Pci[Outer];
        Info->Pci[Outer]  = Info->Pci[Inner];
        Info->Pci[Inner]  = Temp;
      }
    }
  }
}

STATIC
VOID
ConnectStorageControllers (
  VOID
  )
{
  EFI_STATUS           Status;
  EFI_HANDLE           *Handles;
  UINTN                HandleCount;
  UINTN                Index;
  EFI_PCI_IO_PROTOCOL  *PciIo;
  UINT8                BaseClass;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiPciIoProtocolGuid,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    return;
  }

  for (Index = 0; Index < HandleCount; Index++) {
    Status = gBS->OpenProtocol (
                    Handles[Index],
                    &gEfiPciIoProtocolGuid,
                    (VOID **)&PciIo,
                    gImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                    );
    if (EFI_ERROR (Status)) {
      continue;
    }

    BaseClass = 0;
    PciIo->Pci.Read (PciIo, EfiPciIoWidthUint8, 0x0B, 1, &BaseClass);
    gBS->CloseProtocol (Handles[Index], &gEfiPciIoProtocolGuid, gImageHandle, NULL);

    if (BaseClass == MOERAIN_PCI_CLASS_MASS_STORAGE) {
      gBS->ConnectController (Handles[Index], NULL, NULL, TRUE);
    }
  }

  FreePool (Handles);
}

STATIC
VOID
CollectIde (
  IN OUT MOERAIN_HARDWARE_INFO  *Info
  )
{
  EFI_STATUS                Status;
  EFI_HANDLE                *Handles;
  UINTN                     HandleCount;
  UINTN                     Index;
  EFI_DISK_INFO_PROTOCOL    *DiskInfo;
  EFI_BLOCK_IO_PROTOCOL     *BlockIo;
  ATA_IDENTIFY_DATA         IdentifyData;
  UINT32                    IdentifySize;
  UINT32                    Channel;
  UINT32                    Device;
  CHAR8                     ModelAscii[41];
  UINTN                     CharIndex;
  UINT64                    Sectors;
  UINT64                    Lba48Sectors;
  UINT16                    PioModes;
  UINT8                     PioMode;
  UINTN                     Existing;
  MOERAIN_IDE_DEVICE        *Ide;
  EFI_DEVICE_PATH_PROTOCOL  *Path;
  EFI_HANDLE                Parent;
  UINTN                     Controller;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiDiskInfoProtocolGuid,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    return;
  }

  for (Index = 0; Index < HandleCount; Index++) {
    Status = gBS->OpenProtocol (
                    Handles[Index],
                    &gEfiDiskInfoProtocolGuid,
                    (VOID **)&DiskInfo,
                    gImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                    );
    if (EFI_ERROR (Status)) {
      continue;
    }

    if (!CompareGuid (&DiskInfo->Interface, &gEfiDiskInfoIdeInterfaceGuid) &&
        !CompareGuid (&DiskInfo->Interface, &gEfiDiskInfoAhciInterfaceGuid))
    {
      gBS->CloseProtocol (Handles[Index], &gEfiDiskInfoProtocolGuid, gImageHandle, NULL);
      continue;
    }

    if (EFI_ERROR (DiskInfo->WhichIde (DiskInfo, &Channel, &Device))) {
      gBS->CloseProtocol (Handles[Index], &gEfiDiskInfoProtocolGuid, gImageHandle, NULL);
      continue;
    }

    Controller = 0;
    if (CompareGuid (&DiskInfo->Interface, &gEfiDiskInfoAhciInterfaceGuid)) {
      Path = DevicePathFromHandle (Handles[Index]);
      if ((Channel >= 32) || (Path == NULL) ||
          EFI_ERROR (gBS->LocateDevicePath (&gEfiPciIoProtocolGuid, &Path, &Parent))) {
        gBS->CloseProtocol (Handles[Index], &gEfiDiskInfoProtocolGuid, gImageHandle, NULL);
        continue;
      }

      for (Controller = 1; Controller <= Info->AhciCount; Controller++) {
        if (Info->AhciHandle[Controller - 1] == Parent) {
          Info->PortsImplemented[Controller - 1] |= 1U << Channel;
          break;
        }
      }

      // WhichIde returns 0xffff for a directly attached SATA disk.
      if (Device == MAX_UINT16) {
        Device = 0;
      }
    }

    if ((Controller > Info->AhciCount) || (Channel > 0xFF) || (Device > 0xFF)) {
      gBS->CloseProtocol (Handles[Index], &gEfiDiskInfoProtocolGuid, gImageHandle, NULL);
      continue;
    }

    ZeroMem (&IdentifyData, sizeof (IdentifyData));
    IdentifySize = sizeof (IdentifyData);
    if (EFI_ERROR (DiskInfo->Identify (DiskInfo, &IdentifyData, &IdentifySize))) {
      gBS->CloseProtocol (Handles[Index], &gEfiDiskInfoProtocolGuid, gImageHandle, NULL);
      continue;
    }

    if (Info->IdeCount >= MOERAIN_MAX_IDE_DEVICES) {
      gBS->CloseProtocol (Handles[Index], &gEfiDiskInfoProtocolGuid, gImageHandle, NULL);
      continue;
    }

    Existing = 0;
    while (Existing < Info->IdeCount) {
      if ((Info->Ide[Existing].Controller == Controller) && (Info->Ide[Existing].Channel == Channel) && (Info->Ide[Existing].Device == Device)) {
        break;
      }

      Existing++;
    }

    if (Existing != Info->IdeCount) {
      gBS->CloseProtocol (Handles[Index], &gEfiDiskInfoProtocolGuid, gImageHandle, NULL);
      continue;
    }

    Ide = &Info->Ide[Info->IdeCount];
    ZeroMem (Ide, sizeof (*Ide));
    Ide->Present = TRUE;
    Ide->Controller = (UINT8)Controller;
    Ide->Channel = (UINT8)Channel;
    Ide->Device  = (UINT8)Device;
    Ide->Atapi   = (BOOLEAN)((IdentifyData.config & 0xC000) == 0x8000);

    for (CharIndex = 0; CharIndex < 40; CharIndex += 2) {
      ModelAscii[CharIndex]     = IdentifyData.ModelName[CharIndex + 1];
      ModelAscii[CharIndex + 1] = IdentifyData.ModelName[CharIndex];
    }

    ModelAscii[40] = 0;
    while ((ModelAscii[0] == ' ') && (ModelAscii[0] != 0)) {
      CopyMem (ModelAscii, ModelAscii + 1, 40);
    }

    AsciiStrToUnicodeStrS (ModelAscii, Ide->Model, ARRAY_SIZE (Ide->Model));
    TrimLeadingSpaces (Ide->Model);
    TrimTrailingSpaces (Ide->Model);
    if (Ide->Model[0] == 0) {
      if (Ide->Atapi) {
        StrCpyS (Ide->Model, ARRAY_SIZE (Ide->Model), L"CD-ROM");
      } else {
        StrCpyS (Ide->Model, ARRAY_SIZE (Ide->Model), L"Hard Disk");
      }
    }

    Ide->Lba   = (BOOLEAN)((IdentifyData.capabilities_49 & BIT9) != 0);
    Ide->Dma   = (BOOLEAN)((IdentifyData.capabilities_49 & BIT8) != 0);
    Ide->Bit32 = (BOOLEAN)((IdentifyData.capabilities_49 & BIT0) != 0);
    Ide->Lba48 = (BOOLEAN)((IdentifyData.command_set_supported_83 & BIT10) != 0);
    Ide->MultiSector = (UINT8)(IdentifyData.multi_sector_setting & 0xFF);

    PioModes = (UINT16)(IdentifyData.advanced_pio_modes & 0xFF);
    PioMode  = 0;
    while (PioModes != 0) {
      PioMode++;
      PioModes >>= 1;
    }

    Ide->PioMode = (PioMode == 0) ? 0 : (UINT8)(PioMode - 1);

    Lba48Sectors = 0;
    if (Ide->Lba48) {
      Lba48Sectors = ((UINT64)IdentifyData.maximum_lba_for_48bit_addressing[3] << 48) |
                     ((UINT64)IdentifyData.maximum_lba_for_48bit_addressing[2] << 32) |
                     ((UINT64)IdentifyData.maximum_lba_for_48bit_addressing[1] << 16) |
                     (UINT64)IdentifyData.maximum_lba_for_48bit_addressing[0];
    }

    Sectors = Lba48Sectors;
    if (Sectors == 0) {
      Sectors = ((UINT64)IdentifyData.user_addressable_sectors_hi << 16) |
                (UINT64)IdentifyData.user_addressable_sectors_lo;
    }

    Ide->Sectors = Sectors;
    Ide->SizeMb  = Sectors / 2048ULL;

    BlockIo = NULL;
    Status  = gBS->OpenProtocol (
                     Handles[Index],
                     &gEfiBlockIoProtocolGuid,
                     (VOID **)&BlockIo,
                     gImageHandle,
                     NULL,
                     EFI_OPEN_PROTOCOL_GET_PROTOCOL
                     );
    if (!EFI_ERROR (Status) && (BlockIo != NULL) && (BlockIo->Media != NULL)) {
      if (BlockIo->Media->MediaPresent && (BlockIo->Media->BlockSize != 0)) {
        UINT64 Bytes;

        Bytes = (BlockIo->Media->LastBlock + 1) * (UINT64)BlockIo->Media->BlockSize;
        if (!Ide->Atapi) {
          Ide->SizeMb = Bytes / (1024ULL * 1024ULL);
        }
      }

      gBS->CloseProtocol (Handles[Index], &gEfiBlockIoProtocolGuid, gImageHandle, NULL);
    }

    Info->IdeCount++;
    gBS->CloseProtocol (Handles[Index], &gEfiDiskInfoProtocolGuid, gImageHandle, NULL);
  }

  FreePool (Handles);
}

STATIC
BOOLEAN
HasFloppy (
  VOID
  )
{
  EFI_STATUS             Status;
  EFI_HANDLE             *Handles;
  UINTN                  HandleCount;
  UINTN                  Index;
  EFI_BLOCK_IO_PROTOCOL  *BlockIo;
  BOOLEAN                Found;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiBlockIoProtocolGuid,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    return FALSE;
  }

  Found = FALSE;
  for (Index = 0; Index < HandleCount; Index++) {
    Status = gBS->OpenProtocol (
                    Handles[Index],
                    &gEfiBlockIoProtocolGuid,
                    (VOID **)&BlockIo,
                    gImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                    );
    if (EFI_ERROR (Status)) {
      continue;
    }

    if ( (BlockIo->Media != NULL) &&
         BlockIo->Media->MediaPresent &&
         (BlockIo->Media->BlockSize == 512) &&
         (BlockIo->Media->LastBlock == 2879))
    {
      Found = TRUE;
    }

    gBS->CloseProtocol (Handles[Index], &gEfiBlockIoProtocolGuid, gImageHandle, NULL);
    if (Found) {
      break;
    }
  }

  FreePool (Handles);
  return Found;
}

STATIC
VOID
CollectPorts (
  IN OUT MOERAIN_HARDWARE_INFO  *Info
  )
{
  EFI_STATUS  Status;
  EFI_HANDLE  *Handles;
  UINTN       HandleCount;

  Info->SerialCount = 0;
  StrCpyS (Info->SerialPorts, ARRAY_SIZE (Info->SerialPorts), L"None");
  StrCpyS (Info->ParallelPorts, ARRAY_SIZE (Info->ParallelPorts), L"None");

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiSerialIoProtocolGuid,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (!EFI_ERROR (Status)) {
    Info->SerialCount = HandleCount;
    if (HandleCount >= 2) {
      StrCpyS (Info->SerialPorts, ARRAY_SIZE (Info->SerialPorts), L"3F8,2F8");
    } else if (HandleCount == 1) {
      StrCpyS (Info->SerialPorts, ARRAY_SIZE (Info->SerialPorts), L"3F8");
    }

    FreePool (Handles);
  }
}

VOID
MoeRainCollectHardware (
  OUT MOERAIN_HARDWARE_INFO  *Info
  )
{
  UINT64  TotalBytes;

  ZeroMem (Info, sizeof (*Info));

  StrCpyS (Info->BiosVendor, ARRAY_SIZE (Info->BiosVendor), MOERAIN_VENDOR);
  StrCpyS (Info->BiosVersion, ARRAY_SIZE (Info->BiosVersion), MOERAIN_PRODUCT);

  CollectSmbios (Info);
  CollectCpuInfo (Info);

  TotalBytes = Info->TotalMemoryBytes;
  if (TotalBytes == 0) {
    TotalBytes = GetMemoryFromMap ();
    Info->TotalMemoryBytes = TotalBytes;
  }

  Info->TotalMemoryKb = (UINT32)(TotalBytes / 1024ULL);
  if (Info->TotalMemoryKb > 1024) {
    Info->ExtendedMemoryKb = Info->TotalMemoryKb - 1024;
  }

  if (Info->BiosDate[0] == 0) {
    GetCurrentDateString (Info->BiosDate, sizeof (Info->BiosDate));
  }

  CollectPci (Info);
  ConnectStorageControllers ();
  CollectIde (Info);
  CollectPorts (Info);
  Info->FloppyPresent = HasFloppy ();
}
