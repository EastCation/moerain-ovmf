# SPDX-License-Identifier: BSD-2-Clause-Patent
INF MoeRainPkg/UstcIPxe/UstcIPxe.inf
FILE FREEFORM = 2D49A6F3-322B-4CC3-BBF5-C18D08DD54A2 {
!if $(MOERAIN_MODERN) == TRUE
  SECTION RAW = Build/MoeRainModern/USTC.img
!else
  SECTION RAW = Build/MoeRain/USTC.img
!endif
}
