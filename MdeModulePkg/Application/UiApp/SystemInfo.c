/** @file
  Read-only system inventory for the setup home page.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "FrontPage.h"
#include <Protocol/SimpleNetwork.h>

#define HAS_FIELD(Record, Type, Field)  \
  ((Record)->Length >= OFFSET_OF (Type, Field) + sizeof (((Type *)0)->Field))

// SMBIOS strings are one-based and end with a double NUL.
STATIC
CHAR8 *
RecordString (
  IN SMBIOS_STRUCTURE  *Record,
  IN UINT8             Index
  )
{
  CHAR8  *Ptr;

  Ptr = (CHAR8 *)Record + Record->Length;
  while ((Index > 1) && (*Ptr != 0)) {
    Ptr += AsciiStrSize (Ptr);
    Index--;
  }

  return (Index == 1) ? Ptr : "";
}

STATIC
VOID
AddInfo (
  IN EFI_HII_HANDLE  HiiHandle,
  IN VOID            *OpCodes,
  IN EFI_STRING_ID   Label,
  IN CHAR16          *Value
  )
{
  EFI_STRING_ID  Id;

  if (Value[0] != 0) {
    Id = HiiSetString (HiiHandle, 0, Value, NULL);
    if (Id != 0) {
      HiiCreateTextOpCode (OpCodes, Label, 0, Id);
    }
  }
}

// Reuse the banner's formatted values, omitting fields absent on this platform.
STATIC
VOID
AddBannerInfo (
  IN EFI_HII_HANDLE  HiiHandle,
  IN VOID            *OpCodes,
  IN EFI_STRING_ID   Label,
  IN EFI_STRING_ID   Id
  )
{
  CHAR16  *Value;

  Value = HiiGetString (HiiHandle, Id, NULL);
  if (Value != NULL) {
    if (Value[0] != 0) {
      HiiCreateTextOpCode (OpCodes, Label, 0, Id);
    }

    FreePool (Value);
  }
}

STATIC
VOID
AddRecordString (
  IN EFI_HII_HANDLE    HiiHandle,
  IN VOID              *OpCodes,
  IN EFI_STRING_ID     Label,
  IN SMBIOS_STRUCTURE  *Record,
  IN UINT8             Index
  )
{
  CHAR16  Value[128];

  UnicodeSPrint (Value, sizeof (Value), L"%a", RecordString (Record, Index));
  AddInfo (HiiHandle, OpCodes, Label, Value);
}

/** Use configured speed when available, otherwise the module's rated speed. **/
STATIC
UINT32
MemoryRate (
  IN SMBIOS_TABLE_TYPE17  *Module
  )
{
  UINT32  Rate;

  if (!HAS_FIELD (&Module->Hdr, SMBIOS_TABLE_TYPE17, Speed) || (Module->Size == 0)) {
    return 0;
  }

  Rate = 0;
  if (HAS_FIELD (&Module->Hdr, SMBIOS_TABLE_TYPE17, ConfiguredMemoryClockSpeed)) {
    Rate = Module->ConfiguredMemoryClockSpeed;
    if (Rate == MAX_UINT16) {
      Rate = HAS_FIELD (&Module->Hdr, SMBIOS_TABLE_TYPE17, ExtendedConfiguredMemorySpeed) ? Module->ExtendedConfiguredMemorySpeed : 0;
    }
  }

  if (Rate == 0) {
    Rate = Module->Speed;
    if (Rate == MAX_UINT16) {
      Rate = HAS_FIELD (&Module->Hdr, SMBIOS_TABLE_TYPE17, ExtendedSpeed) ? Module->ExtendedSpeed : 0;
    }
  }

  return Rate;
}

VOID
UiCreateSystemInfo (
  IN EFI_HII_HANDLE  HiiHandle,
  IN VOID            *OpCodes
  )
{
  EFI_SMBIOS_PROTOCOL          *Smbios;
  EFI_SMBIOS_HANDLE            Handle;
  SMBIOS_STRUCTURE_POINTER     Table;
  SMBIOS_TABLE_TYPE0           *Bios;
  SMBIOS_TABLE_TYPE1           *System;
  SMBIOS_TABLE_TYPE3           *Chassis;
  SMBIOS_TABLE_TYPE45          *Me;
  EFI_SIMPLE_NETWORK_PROTOCOL  *Network;
  EFI_TIME                     Time;
  EFI_GUID                     Uuid;
  EFI_GUID                     UnsetUuid;
  CHAR16                       Value[64];
  CHAR8                        *Name;
  UINT8                        *Mac;
  UINT32                       Rate;
  UINT32                       ModuleRate;

  Bios    = NULL;
  System  = NULL;
  Chassis = NULL;
  Me      = NULL;
  Rate    = 0;
  Handle  = SMBIOS_HANDLE_PI_RESERVED;
  if (!EFI_ERROR (gBS->LocateProtocol (&gEfiSmbiosProtocolGuid, NULL, (VOID **)&Smbios))) {
    while (!EFI_ERROR (Smbios->GetNext (Smbios, &Handle, NULL, &Table.Hdr, NULL))) {
      switch (Table.Hdr->Type) {
        case SMBIOS_TYPE_BIOS_INFORMATION:
          Bios = Table.Type0;
          break;
        case SMBIOS_TYPE_SYSTEM_INFORMATION:
          System = Table.Type1;
          break;
        case SMBIOS_TYPE_SYSTEM_ENCLOSURE:
          Chassis = Table.Type3;
          break;
        case SMBIOS_TYPE_MEMORY_DEVICE:
          ModuleRate = MemoryRate (Table.Type17);
          if ((ModuleRate != 0) && ((Rate == 0) || (ModuleRate < Rate))) {
            Rate = ModuleRate;
          }

          break;
        case SMBIOS_TYPE_FIRMWARE_INVENTORY_INFORMATION:
          if (HAS_FIELD (Table.Hdr, SMBIOS_TABLE_TYPE45, FirmwareVersion)) {
            Name = RecordString (Table.Hdr, Table.Type45->FirmwareComponentName);
            if ((AsciiStrCmp (Name, "Intel ME") == 0) || (AsciiStrStr (Name, "Intel Management Engine") != NULL)) {
              Me = Table.Type45;
            }
          }

          break;
      }
    }
  }

  HiiCreateTextOpCode (OpCodes, STRING_TOKEN (STR_INFO_SYSTEM), 0, 0);
  if (!EFI_ERROR (gRT->GetTime (&Time, NULL))) {
    UnicodeSPrint (Value, sizeof (Value), L"%04u-%02u-%02u  %02u:%02u:%02u", Time.Year, Time.Month, Time.Day, Time.Hour, Time.Minute, Time.Second);
    AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_CLOCK), Value);
  }

#if defined (MDE_CPU_X64)
  AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_ARCH), L"x86-64");
#elif defined (MDE_CPU_AARCH64)
  AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_ARCH), L"ARM64");
#elif defined (MDE_CPU_RISCV64)
  AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_ARCH), L"RISC-V RV64");
#endif
  UnicodeSPrint (Value, sizeof (Value), L"%u.%02u", gST->Hdr.Revision >> 16, gST->Hdr.Revision & MAX_UINT16);
  AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_UEFI), Value);
  if ((Bios != NULL) && HAS_FIELD (&Bios->Hdr, SMBIOS_TABLE_TYPE0, BiosReleaseDate)) {
    AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_BIOS), &Bios->Hdr, Bios->BiosVersion);
    AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_DATE), &Bios->Hdr, Bios->BiosReleaseDate);
    if (HAS_FIELD (&Bios->Hdr, SMBIOS_TABLE_TYPE0, EmbeddedControllerFirmwareMinorRelease) &&
        (Bios->EmbeddedControllerFirmwareMajorRelease != MAX_UINT8) && (Bios->EmbeddedControllerFirmwareMinorRelease != MAX_UINT8))
    {
      UnicodeSPrint (Value, sizeof (Value), L"%u.%02u", Bios->EmbeddedControllerFirmwareMajorRelease, Bios->EmbeddedControllerFirmwareMinorRelease);
      AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_EC), Value);
    }
  }

  if (Me != NULL) {
    AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_ME), &Me->Hdr, Me->FirmwareVersion);
  }

  HiiCreateTextOpCode (OpCodes, STRING_TOKEN (STR_INFO_DEVICE), 0, 0);
  if (gST->FirmwareVendor != NULL) {
    AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_VENDOR), gST->FirmwareVendor);
  }

  if ((System != NULL) && HAS_FIELD (&System->Hdr, SMBIOS_TABLE_TYPE1, SerialNumber)) {
    AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_MAKER), &System->Hdr, System->Manufacturer);
    AddBannerInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_PRODUCT), STRING_TOKEN (STR_FRONT_PAGE_COMPUTER_MODEL));
    AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_SERIAL), &System->Hdr, System->SerialNumber);
    if (HAS_FIELD (&System->Hdr, SMBIOS_TABLE_TYPE1, Uuid)) {
      CopyMem (&Uuid, &System->Uuid, sizeof (Uuid));
      SetMem (&UnsetUuid, sizeof (UnsetUuid), MAX_UINT8);
      if (!IsZeroGuid (&Uuid) && !CompareGuid (&Uuid, &UnsetUuid)) {
        UnicodeSPrint (Value, sizeof (Value), L"%g", &Uuid);
        AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_UUID), Value);
      }
    }
  }

  if ((Chassis != NULL) && HAS_FIELD (&Chassis->Hdr, SMBIOS_TABLE_TYPE3, AssetTag)) {
    AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_ASSET), &Chassis->Hdr, Chassis->AssetTag);
  }

  if (!EFI_ERROR (gBS->LocateProtocol (&gEfiSimpleNetworkProtocolGuid, NULL, (VOID **)&Network)) &&
      (Network->Mode != NULL) && (Network->Mode->HwAddressSize == 6))
  {
    Mac = Network->Mode->CurrentAddress.Addr;
    if (!IsZeroBuffer (Mac, 6) && ((Mac[0] & BIT0) == 0)) {
      UnicodeSPrint (Value, sizeof (Value), L"%02x:%02x:%02x:%02x:%02x:%02x", Mac[0], Mac[1], Mac[2], Mac[3], Mac[4], Mac[5]);
      AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_MAC), Value);
    }
  }

  HiiCreateTextOpCode (OpCodes, STRING_TOKEN (STR_INFO_HW), 0, 0);
  AddBannerInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_CPU), STRING_TOKEN (STR_FRONT_PAGE_CPU_MODEL));
  AddBannerInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_SPEED), STRING_TOKEN (STR_FRONT_PAGE_CPU_SPEED));
  AddBannerInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_RAM), STRING_TOKEN (STR_FRONT_PAGE_MEMORY_SIZE));
  if (Rate != 0) {
    UnicodeSPrint (Value, sizeof (Value), L"%u MT/s", Rate);
    AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_RATE), Value);
  }

}

STATIC
VOID
AddMemorySlot (
  IN EFI_HII_HANDLE       HiiHandle,
  IN VOID                 *OpCodes,
  IN SMBIOS_TABLE_TYPE17  *Module
  )
{
  UINT32  Size;
  UINT32  Rate;
  CHAR16  Value[32];

  if (!HAS_FIELD (&Module->Hdr, SMBIOS_TABLE_TYPE17, DeviceLocator)) {
    return;
  }

  AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_DIMM_SLOT), &Module->Hdr, Module->DeviceLocator);
  Size = Module->Size;
  if (Size == 0) {
    HiiCreateTextOpCode (OpCodes, STRING_TOKEN (STR_DIMM_SIZE), 0, STRING_TOKEN (STR_DIMM_EMPTY));
    return;
  }

  if (Size == MAX_UINT16) {
    StrCpyS (Value, ARRAY_SIZE (Value), L"--");
  } else if (Size == 0x7FFF) {
    if (!HAS_FIELD (&Module->Hdr, SMBIOS_TABLE_TYPE17, ExtendedSize)) {
      return;
    }

    UnicodeSPrint (Value, sizeof (Value), L"%u MB", Module->ExtendedSize & MAX_INT32);
  } else {
    UnicodeSPrint (Value, sizeof (Value), L"%u %s", Size & MAX_INT16, (Size & BIT15) ? L"KB" : L"MB");
  }

  AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_DIMM_SIZE), Value);
  Rate = MemoryRate (Module);
  if (Rate != 0) {
    UnicodeSPrint (Value, sizeof (Value), L"%u MT/s", Rate);
    AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_RATE), Value);
  }

  if (HAS_FIELD (&Module->Hdr, SMBIOS_TABLE_TYPE17, PartNumber)) {
    AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_MAKER), &Module->Hdr, Module->Manufacturer);
    AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_DIMM_PART), &Module->Hdr, Module->PartNumber);
  }
}

/** Emit one set of rows per socket, cache or memory device, in SMBIOS order. **/
VOID
UiCreateHardwareDetails (
  IN EFI_HII_HANDLE  HiiHandle,
  IN VOID            *OpCodes
  )
{
  EFI_SMBIOS_PROTOCOL       *Smbios;
  EFI_SMBIOS_HANDLE         Handle;
  SMBIOS_STRUCTURE_POINTER  Table;
  SMBIOS_TABLE_TYPE4        *Cpu;
  SMBIOS_TABLE_TYPE7        *Cache;
  UINT16                    Cores;
  UINT16                    Threads;
  UINT64                    Size;
  CHAR16                    Value[64];

  if (EFI_ERROR (gBS->LocateProtocol (&gEfiSmbiosProtocolGuid, NULL, (VOID **)&Smbios))) {
    return;
  }

  UnicodeSPrint (Value, sizeof (Value), L"%u.%u", Smbios->MajorVersion, Smbios->MinorVersion);
  AddInfo (HiiHandle, OpCodes, HiiSetString (HiiHandle, 0, L"SMBIOS", NULL), Value);
  Handle = SMBIOS_HANDLE_PI_RESERVED;
  while (!EFI_ERROR (Smbios->GetNext (Smbios, &Handle, NULL, &Table.Hdr, NULL))) {
    switch (Table.Hdr->Type) {
      case SMBIOS_TYPE_BASEBOARD_INFORMATION:
        if (HAS_FIELD (Table.Hdr, SMBIOS_TABLE_TYPE2, Version)) {
          AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_BOARD_MODEL), Table.Hdr, Table.Type2->ProductName);
          AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_BOARD_VERSION), Table.Hdr, Table.Type2->Version);
        }

        break;
      case SMBIOS_TYPE_PROCESSOR_INFORMATION:
        Cpu = Table.Type4;
        if (!HAS_FIELD (Table.Hdr, SMBIOS_TABLE_TYPE4, Status) || ((Cpu->Status & SMBIOS_TYPE4_CPU_SOCKET_POPULATED) == 0)) {
          break;
        }

        AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_CPU_SOCKET), Table.Hdr, Cpu->Socket);
        AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_CPU), Table.Hdr, Cpu->ProcessorVersion);
        AddRecordString (HiiHandle, OpCodes, STRING_TOKEN (STR_INFO_MAKER), Table.Hdr, Cpu->ProcessorManufacturer);
        if (HAS_FIELD (Table.Hdr, SMBIOS_TABLE_TYPE4, ThreadCount)) {
          Cores   = Cpu->CoreCount;
          Threads = Cpu->ThreadCount;
          if (Cores == MAX_UINT8) {
            Cores = HAS_FIELD (Table.Hdr, SMBIOS_TABLE_TYPE4, CoreCount2) ? Cpu->CoreCount2 : 0;
          }

          if (Threads == MAX_UINT8) {
            Threads = HAS_FIELD (Table.Hdr, SMBIOS_TABLE_TYPE4, ThreadCount2) ? Cpu->ThreadCount2 : 0;
          }

          if ((Cores != 0) && (Threads != 0)) {
            UnicodeSPrint (Value, sizeof (Value), L"%u / %u", Cores, Threads);
            AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_CPU_COUNTS), Value);
          }
        }

        break;
      case SMBIOS_TYPE_CACHE_INFORMATION:
        Cache = Table.Type7;
        if (!HAS_FIELD (Table.Hdr, SMBIOS_TABLE_TYPE7, InstalledSize)) {
          break;
        }

        Size = Cache->InstalledSize.Size;
        if ((Size == MAX_INT16) && Cache->InstalledSize.Granularity64K && HAS_FIELD (Table.Hdr, SMBIOS_TABLE_TYPE7, InstalledSize2)) {
          Size = LShiftU64 (Cache->InstalledSize2.Size, Cache->InstalledSize2.Granularity64K ? 6 : 0);
        } else if (Cache->InstalledSize.Granularity64K) {
          Size = LShiftU64 (Size, 6);
        }

        if (Size != 0) {
          UnicodeSPrint (Value, sizeof (Value), L"L%u  %Lu KB", (Cache->CacheConfiguration & 7) + 1, Size);
          AddInfo (HiiHandle, OpCodes, STRING_TOKEN (STR_CPU_CACHE), Value);
        }

        break;
      case SMBIOS_TYPE_MEMORY_DEVICE:
        AddMemorySlot (HiiHandle, OpCodes, Table.Type17);
        break;
    }
  }
}
