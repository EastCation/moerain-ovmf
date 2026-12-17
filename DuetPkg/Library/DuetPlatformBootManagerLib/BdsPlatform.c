/** @file MoeRain DUET console and boot policy.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#include "BdsPlatform.h"

extern EFI_GUID  gMoeRainBootOptionsReadyProtocolGuid;

VOID GetSystemTablesFromHob (VOID);
VOID UpdateMemoryMap (VOID);

STATIC ACPI_HID_DEVICE_PATH  mKeyboard = {
  { ACPI_DEVICE_PATH, ACPI_DP, { sizeof (ACPI_HID_DEVICE_PATH), 0 } },
  EISA_PNP_ID (0x0303), 0
};

STATIC struct {
  USB_CLASS_DEVICE_PATH       Class;
  EFI_DEVICE_PATH_PROTOCOL    End;
} mUsbKeyboard = {
  { { MESSAGING_DEVICE_PATH, MSG_USB_CLASS_DP, { sizeof (USB_CLASS_DEVICE_PATH), 0 } },
    0xffff, 0xffff, 3, 1, 1 },
  { END_DEVICE_PATH_TYPE, END_ENTIRE_DEVICE_PATH_SUBTYPE, { END_DEVICE_PATH_LENGTH, 0 } }
};

VOID
EFIAPI
PlatformBootManagerBeforeConsole (
  VOID
  )
{
  EFI_HANDLE                *Handles;
  UINTN                     Count;
  UINTN                     Index;
  EFI_DEVICE_PATH_PROTOCOL  *Path;
  EFI_PCI_IO_PROTOCOL       *Io;
  PCI_TYPE00                Pci;

  UpdateMemoryMap ();
  GetSystemTablesFromHob ();
  // Use the published root handles for both PCI and PCIe bridges.
  if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiPciRootBridgeIoProtocolGuid, NULL, &Count, &Handles))) {
    for (Index = 0; Index < Count; Index++) {
      gBS->ConnectController (Handles[Index], NULL, NULL, FALSE);
    }

    FreePool (Handles);
  }

  EfiEventGroupSignal (&gRootBridgesConnectedEventGroupGuid);
  EfiEventGroupSignal (&gEfiEndOfDxeEventGroupGuid);
  EfiBootManagerDispatchDeferredImages ();
  // UHCI/EHCI take ownership through PcdTurnOffUsbLegacySupport.
  EfiBootManagerUpdateConsoleVariable (ConInDev, &mUsbKeyboard.Class.Header, NULL);
  EfiBootManagerUpdateConsoleVariable (ConIn, &mUsbKeyboard.Class.Header, NULL);
  if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiPciIoProtocolGuid, NULL, &Count, &Handles))) {
    for (Index = 0; Index < Count; Index++) {
      if (EFI_ERROR (gBS->HandleProtocol (Handles[Index], &gEfiPciIoProtocolGuid, (VOID **)&Io)) ||
          EFI_ERROR (Io->Pci.Read (Io, EfiPciIoWidthUint32, 0, sizeof (Pci) / sizeof (UINT32), &Pci))) {
        continue;
      }

      if (IS_PCI_LPC (&Pci) || ((Pci.Hdr.VendorId == 0x8086) &&
          ((Pci.Hdr.DeviceId == 0x7000) || (Pci.Hdr.DeviceId == 0x7110)))) {
        Path = AppendDevicePathNode (DevicePathFromHandle (Handles[Index]), &mKeyboard.Header);
        if (Path != NULL) {
          EfiBootManagerUpdateConsoleVariable (ConIn, Path, NULL);
          FreePool (Path);
        }
      } else if (IS_PCI_DISPLAY (&Pci) || IS_PCI_VGA (&Pci)) {
        Io->Attributes (Io, EfiPciIoAttributeOperationEnable, EFI_PCI_DEVICE_ENABLE, NULL);
        EfiBootManagerConnectVideoController (Handles[Index]);
      }
    }

    FreePool (Handles);
  }

  PlatformRegisterFvBootOption (&gUiAppFileGuid, L"EFI Firmware Setup", LOAD_OPTION_ACTIVE | LOAD_OPTION_CATEGORY_APP, TRUE);
}

VOID
EFIAPI
PlatformBootManagerAfterConsole (
  VOID
  )
{
  EFI_HANDLE  ReadyHandle;

  EfiBootManagerConnectAll ();
  if (LoadDuetExtras ()) {
    // Give the new storage drivers a chance to bind before refreshing BootOrder.
    EfiBootManagerConnectAll ();
  }

  EfiBootManagerRefreshAllBootOption ();
  RemoveStaleFvFileOptions ();

  // On a fresh disk BootOrder is empty until the first refresh. Dispatch
  // the splash now so Esc sees the same devices as normal BDS boot.
  ReadyHandle = NULL;
  if (!EFI_ERROR (gBS->InstallProtocolInterface (&ReadyHandle, &gMoeRainBootOptionsReadyProtocolGuid, EFI_NATIVE_INTERFACE, NULL))) {
    gDS->Dispatch ();
  }
}

VOID
EFIAPI
PlatformBootManagerWaitCallback (
  UINT16  TimeoutRemain
  )
{
  // MoeRainBootSplash owns the setup and boot menu key windows.
}
