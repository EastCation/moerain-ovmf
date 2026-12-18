/** @file Localize firmware tools without changing persistent Boot#### descriptions.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#pragma once
#include <Library/MoeRainLanguage.h>

STATIC inline
CHAR16 *
MoeRainBootLabel (
  IN CHAR16  *Description
  )
{
  if (MoeRainChinese ()) {
    if ((StrCmp (Description, L"EFI Firmware Setup") == 0) ||
        (StrCmp (Description, L"UiApp") == 0))
    {
      return L"EFI 固件设置";
    }

    if (StrCmp (Description, L"EFI Internal Shell") == 0) {
      return L"内置 EFI Shell";
    }

    if (StrCmp (Description, L"USTC iPXE Network Boot") == 0) {
      return L"中国科大 iPXE 网络启动";
    }
  }

  return Description;
}
