/** @file Dispatch the Modern splash after the platform has populated BootOrder.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#pragma once
#include <Library/DxeServicesTableLib.h>
#include <Library/UefiBootServicesTableLib.h>

extern EFI_GUID  gMoeRainBootOptionsReadyProtocolGuid;

STATIC
VOID
MoeRainStartSplash (
  VOID
  )
{
  EFI_HANDLE  Handle;

  Handle = NULL;
  if (!EFI_ERROR (gBS->InstallProtocolInterface (&Handle, &gMoeRainBootOptionsReadyProtocolGuid, EFI_NATIVE_INTERFACE, NULL))) {
    gDS->Dispatch ();
  }
}
