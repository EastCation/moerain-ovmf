/** @file Load the optional second FV from the DUET variable-store volume.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#include "BdsPlatform.h"
#include <Protocol/FirmwareVolume2.h>
#include <Protocol/SimpleFileSystem.h>

#define SIZE_3MB  (3 * SIZE_1MB)

extern EFI_GUID  gDuetBootVolumeProtocolGuid;
extern EFI_GUID  gUefiShellFileGuid;
extern EFI_GUID  gMoeRainIPxeFileGuid;

STATIC EFI_GUID  mExtrasGuid = { 0x207f515f, 0x3299, 0x433b, { 0xbd, 0xd0, 0x67, 0xae, 0x8b, 0xc8, 0x27, 0xc4 } };

STATIC
VOID
RegisterTool (
  IN EFI_HANDLE  FvHandle,
  IN EFI_GUID    *Guid,
  IN CHAR16      *Name
  )
{
  EFI_FIRMWARE_VOLUME2_PROTOCOL       *Fv;
  MEDIA_FW_VOL_FILEPATH_DEVICE_PATH  Node;
  EFI_DEVICE_PATH_PROTOCOL           *Path;
  EFI_BOOT_MANAGER_LOAD_OPTION       Option;
  EFI_BOOT_MANAGER_LOAD_OPTION       *Options;
  EFI_FV_FILETYPE                    Type;
  EFI_FV_FILE_ATTRIBUTES             Attributes;
  UINT32                             Auth;
  UINTN                              Size;
  UINTN                              Count;

  if (EFI_ERROR (gBS->HandleProtocol (FvHandle, &gEfiFirmwareVolume2ProtocolGuid, (VOID **)&Fv)) ||
      EFI_ERROR (Fv->ReadFile (Fv, Guid, NULL, &Size, &Type, &Attributes, &Auth)) ||
      (Type != EFI_FV_FILETYPE_APPLICATION)) {
    return;
  }

  EfiInitializeFwVolDevicepathNode (&Node, Guid);
  Path = AppendDevicePathNode (DevicePathFromHandle (FvHandle), &Node.Header);
  if (Path == NULL) {
    return;
  }

  if (!EFI_ERROR (EfiBootManagerInitializeLoadOption (
                    &Option, LoadOptionNumberUnassigned, LoadOptionTypeBoot,
                    LOAD_OPTION_ACTIVE | LOAD_OPTION_CATEGORY_APP, Name, Path, NULL, 0
                    ))) {
    Options = EfiBootManagerGetLoadOptions (&Count, LoadOptionTypeBoot);
    if (EfiBootManagerFindLoadOption (&Option, Options, Count) == -1) {
      EfiBootManagerAddLoadOptionVariable (&Option, MAX_UINTN);
    }

    EfiBootManagerFreeLoadOptions (Options, Count);
    EfiBootManagerFreeLoadOption (&Option);
  }

  FreePool (Path);
}

BOOLEAN
LoadDuetExtras (
  VOID
  )
{
  EFI_HANDLE                       BootVolume;
  EFI_HANDLE                       FvHandle;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL  *Fs;
  EFI_FILE_PROTOCOL                *Root;
  EFI_FILE_PROTOCOL                *File;
  EFI_FIRMWARE_VOLUME_HEADER       *Fv;
  EFI_STATUS                       Status;
  UINTN                            Size;
  UINT32                           Crc;

  Size = sizeof (BootVolume);
  if (EFI_ERROR (gBS->LocateHandle (ByProtocol, &gDuetBootVolumeProtocolGuid, NULL, &Size, &BootVolume)) ||
      EFI_ERROR (gBS->HandleProtocol (BootVolume, &gEfiSimpleFileSystemProtocolGuid, (VOID **)&Fs)) ||
      EFI_ERROR (Fs->OpenVolume (Fs, &Root))) {
    return FALSE;
  }

  Status = Root->Open (Root, &File, L"\\MOERAIN.FV", EFI_FILE_MODE_READ, 0);
  Root->Close (Root);
  if (EFI_ERROR (Status)) {
    return FALSE;
  }

  // The 3 MiB FV is followed by a CRC32 to detect incomplete disk updates.
  Size = SIZE_3MB + sizeof (Crc);
  Fv   = AllocatePages (EFI_SIZE_TO_PAGES (Size));
  if (Fv == NULL) {
    File->Close (File);
    return FALSE;
  }

  Status = File->Read (File, &Size, Fv);
  File->Close (File);
  if (EFI_ERROR (Status) || (Size != SIZE_3MB + sizeof (Crc)) ||
      (Fv->Signature != EFI_FVH_SIGNATURE) || (Fv->FvLength != SIZE_3MB) ||
      (Fv->ExtHeaderOffset < sizeof (*Fv)) ||
      !CompareGuid ((EFI_GUID *)((UINT8 *)Fv + Fv->ExtHeaderOffset), &mExtrasGuid) ||
      EFI_ERROR (gBS->CalculateCrc32 (Fv, SIZE_3MB, &Crc)) ||
      (Crc != *(UINT32 *)((UINT8 *)Fv + SIZE_3MB))) {
    FreePages (Fv, EFI_SIZE_TO_PAGES (SIZE_3MB + sizeof (Crc)));
    return FALSE;
  }

  // Once published, the FVB protocol retains the backing pages.
  FvHandle = NULL;
  Status   = gDS->ProcessFirmwareVolume (Fv, SIZE_3MB, &FvHandle);
  if (EFI_ERROR (Status)) {
    if (FvHandle == NULL) {
      FreePages (Fv, EFI_SIZE_TO_PAGES (Size));
    }

    return FALSE;
  }

  gDS->Dispatch ();
  RegisterTool (FvHandle, &gUefiShellFileGuid, L"EFI Internal Shell");
  RegisterTool (FvHandle, &gMoeRainIPxeFileGuid, L"USTC iPXE Network Boot");
  return TRUE;
}
