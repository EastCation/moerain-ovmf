/** @file Launch iPXE from its original ESP so it can find autoexec.ipxe.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#include <PiDxe.h>
#include <Library/BaseMemoryLib.h>
#include <Protocol/RamDisk.h>
#include <Protocol/SimpleFileSystem.h>
#include <Library/DevicePathLib.h>
#include <Library/DxeServicesLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/MoeRainLanguage.h>

STATIC EFI_GUID  mEspGuid = { 0x2d49a6f3, 0x322b, 0x4cc3, { 0xbb, 0xf5, 0xc1, 0x8d, 0x08, 0xdd, 0x54, 0xa2 } };

EFI_STATUS
EFIAPI
UefiMain (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_RAM_DISK_PROTOCOL     *RamDisk;
  EFI_DEVICE_PATH_PROTOCOL  *DiskPath;
  EFI_DEVICE_PATH_PROTOCOL  *Path;
  EFI_HANDLE                *Volumes;
  UINTN                     Count;
  UINTN                     Index;
  UINTN                     PrefixSize;
  EFI_HANDLE                Child;
  VOID                      *Buffer;
  UINTN                     Size;
  EFI_STATUS                Status;

  Status = gBS->LocateProtocol (&gEfiRamDiskProtocolGuid, NULL, (VOID **)&RamDisk);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = GetSectionFromFv (&mEspGuid, EFI_SECTION_RAW, 0, &Buffer, &Size);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = RamDisk->Register ((UINTN)Buffer, Size, &gEfiVirtualDiskGuid, NULL, &DiskPath);
  if (EFI_ERROR (Status)) {
    FreePool (Buffer);
    return Status;
  }

  // PartitionDxe may expose the FAT filesystem on an HD() child handle.
  // Match only this RAM disk, never an unrelated disk's fallback loader.
  PrefixSize = GetDevicePathSize (DiskPath) - END_DEVICE_PATH_LENGTH;
  Status = gBS->LocateHandleBuffer (ByProtocol, &gEfiSimpleFileSystemProtocolGuid, NULL, &Count, &Volumes);
  if (!EFI_ERROR (Status)) {
    Status = EFI_NOT_FOUND;
    for (Index = 0; Index < Count; Index++) {
      Path = DevicePathFromHandle (Volumes[Index]);
      if ((Path == NULL) || (GetDevicePathSize (Path) < PrefixSize) ||
          (CompareMem (Path, DiskPath, PrefixSize) != 0)) {
        continue;
      }

      Path = FileDevicePath (Volumes[Index], EFI_REMOVABLE_MEDIA_FILE_NAME);
      if (Path == NULL) {
        Status = EFI_OUT_OF_RESOURCES;
        break;
      }

      Status = gBS->LoadImage (FALSE, ImageHandle, Path, NULL, 0, &Child);
      FreePool (Path);
      if (!EFI_ERROR (Status)) {
        Print (MoeRainChinese () ? L"中国科大 iPXE：正在启动 BOOTX64.EFI\r\n" : L"USTC iPXE: starting BOOTX64.EFI\r\n");
        Status = gBS->StartImage (Child, NULL, NULL);
        break;
      }
    }

    FreePool (Volumes);
  }

  if (!EFI_ERROR (RamDisk->Unregister (DiskPath))) {
    FreePool (Buffer);
  }

  if (EFI_ERROR (Status)) {
    Print (MoeRainChinese () ? L"中国科大 iPXE 网络启动失败：%r\r\n" : L"USTC iPXE: %r\r\n", Status);
    gBS->Stall (3000000);
  }

  return Status;
}
