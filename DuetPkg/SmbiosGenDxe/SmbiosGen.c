/** @file
  Publish the legacy BIOS hardware inventory through EFI_SMBIOS_PROTOCOL.

  Copyright (c) 2009 - 2011, Intel Corporation. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Guid/SmBios.h>
#include <Protocol/Smbios.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/UefiBootServicesTableLib.h>

EFI_STATUS
EFIAPI
SmbiosGenEntrypoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_HOB_GUID_TYPE        *Hob;
  SMBIOS_TABLE_ENTRY_POINT *Entry;
  EFI_SMBIOS_PROTOCOL      *Smbios;
  EFI_SMBIOS_TABLE_HEADER  *Record;
  EFI_SMBIOS_HANDLE        Handle;
  EFI_STATUS               Status;
  UINT8                    *Next;
  UINT8                    *End;

  Hob = GetFirstGuidHob (&gEfiSmbiosTableGuid);
  if ((Hob == NULL) || (GET_GUID_HOB_DATA_SIZE (Hob) < sizeof (EFI_PHYSICAL_ADDRESS))) {
    return EFI_NOT_FOUND;
  }

  Entry = (SMBIOS_TABLE_ENTRY_POINT *)(UINTN)*(EFI_PHYSICAL_ADDRESS *)GET_GUID_HOB_DATA (Hob);
  if ((Entry == NULL) || (Entry->TableAddress == 0)) {
    return EFI_NOT_FOUND;
  }

  Status = gBS->LocateProtocol (&gEfiSmbiosProtocolGuid, NULL, (VOID **)&Smbios);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Next = (UINT8 *)(UINTN)Entry->TableAddress;
  End  = Next + Entry->TableLength;
  while ((UINTN)(End - Next) >= sizeof (*Record)) {
    Record = (EFI_SMBIOS_TABLE_HEADER *)Next;
    if (Record->Type == SMBIOS_TYPE_END_OF_TABLE) {
      break;
    }

    // Check both the fixed portion and the terminating double NUL before Add.
    if ((Record->Length < sizeof (*Record)) || (Record->Length > End - Next)) {
      return EFI_COMPROMISED_DATA;
    }

    Next += Record->Length;
    while ((End - Next >= 2) && ((Next[0] != 0) || (Next[1] != 0))) {
      Next++;
    }

    if (End - Next < 2) {
      return EFI_COMPROMISED_DATA;
    }

    Next += 2;
    switch (Record->Type) {
      case SMBIOS_TYPE_BIOS_INFORMATION:
      case SMBIOS_TYPE_SYSTEM_INFORMATION:
      case SMBIOS_TYPE_BASEBOARD_INFORMATION:
      case SMBIOS_TYPE_SYSTEM_ENCLOSURE:
      case SMBIOS_TYPE_PROCESSOR_INFORMATION:
      case SMBIOS_TYPE_CACHE_INFORMATION:
      case SMBIOS_TYPE_PHYSICAL_MEMORY_ARRAY:
      case SMBIOS_TYPE_MEMORY_DEVICE:
      case SMBIOS_TYPE_MEMORY_ARRAY_MAPPED_ADDRESS:
      case SMBIOS_TYPE_MEMORY_DEVICE_MAPPED_ADDRESS:
      case SMBIOS_TYPE_FIRMWARE_INVENTORY_INFORMATION:
        // Keep references between sockets, caches, arrays and DIMMs intact.
        Handle = Record->Handle;
        Status = Smbios->Add (Smbios, NULL, &Handle, Record);
        if (EFI_ERROR (Status)) {
          DEBUG ((DEBUG_WARN, "DUET: SMBIOS type %u handle %x: %r\n", Record->Type, Record->Handle, Status));
        }

        break;
    }
  }

  return EFI_SUCCESS;
}
