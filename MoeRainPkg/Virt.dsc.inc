## @file Shared settings for the two non-PC virtual platforms.
# SPDX-License-Identifier: BSD-2-Clause-Patent
##
[BuildOptions]
  GCC:*_*_*_CC_FLAGS = -DMOERAIN_VIRT
  CLANGDWARF:*_*_*_CC_FLAGS = -DMOERAIN_VIRT -Wno-typedef-redefinition

[PcdsFixedAtBuild]
  gEfiMdePkgTokenSpaceGuid.PcdUefiVariableDefaultPlatformLang|"zh-CN"
  gEfiMdeModulePkgTokenSpaceGuid.PcdFirmwareVendor|L"MoeRain"

[PcdsDynamicDefault]
  gEfiMdePkgTokenSpaceGuid.PcdUefiVariableDefaultPlatformLangCodes|"zh-CN;en-US;fr-FR"
