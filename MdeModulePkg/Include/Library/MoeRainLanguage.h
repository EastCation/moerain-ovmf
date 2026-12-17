/** @file Language selection for text outside HII forms.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#pragma once
#include <Library/BaseLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiLib.h>

STATIC inline
BOOLEAN
MoeRainChinese (
  VOID
  )
{
  CHAR8    *Language;
  BOOLEAN  Chinese;

  if (EFI_ERROR (GetEfiGlobalVariable2 (L"PlatformLang", (VOID **)&Language, NULL))) {
    return FALSE;
  }

  Chinese = (BOOLEAN)(AsciiStriCmp (Language, "zh-CN") == 0);
  FreePool (Language);
  return Chinese;
}
