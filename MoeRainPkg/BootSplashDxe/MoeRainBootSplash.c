/** @file
  Award/AMI style POST splash for the MoeRain EFI Loader.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "MoeRainHardware.h"
#ifndef MOERAIN_MODERN
#include "MoeRainEpaLogo.h"
#endif

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>

#include <Protocol/FirmwareVolume2.h>
#include <Protocol/GraphicsOutput.h>
#include <Protocol/SimpleTextIn.h>
#include <Protocol/SimpleTextOut.h>
#include <Protocol/SuperIo.h>

#include <Pi/PiFirmwareFile.h>

#define BOX_H   ((CHAR16)0x2550)
#define BOX_V   ((CHAR16)0x2551)
#define BOX_TL  ((CHAR16)0x2554)
#define BOX_TR  ((CHAR16)0x2557)
#define BOX_BL  ((CHAR16)0x255A)
#define BOX_BR  ((CHAR16)0x255D)
#define BOX_ML  ((CHAR16)0x2560)
#define BOX_MR  ((CHAR16)0x2563)
#define BOX_TD  ((CHAR16)0x2566)
#define BOX_BU  ((CHAR16)0x2569)
#define BOX_CR  ((CHAR16)0x256C)

STATIC EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *mConOut;
STATIC UINTN                            mColumns;
STATIC UINTN                            mRows;
STATIC UINTN                            mBoxWidth;
STATIC UINTN                            mInnerWidth;
STATIC UINTN                            mLeftWidth;
STATIC UINTN                            mRightWidth;
STATIC UINTN                            mLeftMargin;
STATIC CHAR16                           mMarginString[256];

STATIC EFI_GUID  mUiAppGuid = {
  0x462CAA21, 0x7614, 0x4503, { 0x83, 0x6E, 0x8A, 0xB6, 0xF4, 0x66, 0x23, 0x31 }
};

STATIC EFI_GUID  mBootManagerMenuGuid = {
  0xEEC25BDC, 0x67F2, 0x4D95, { 0xB1, 0xD5, 0xF8, 0x1B, 0x20, 0x39, 0xD1, 0x1D }
};

#ifndef MOERAIN_MODERN
STATIC
VOID
SetColor (
  IN UINTN  Attribute
  )
{
  if (mConOut != NULL) {
    mConOut->SetAttribute (mConOut, Attribute);
  }
}

STATIC
VOID
ClearScreen (
  IN UINTN  Attribute
  )
{
  if (mConOut == NULL) {
    return;
  }

  mConOut->SetAttribute (mConOut, Attribute);
  mConOut->ClearScreen (mConOut);
  mConOut->SetCursorPosition (mConOut, 0, 0);
}

STATIC
VOID
PrintAt (
  IN UINTN         Column,
  IN UINTN         Row,
  IN CONST CHAR16  *Format,
  ...
  )
{
  CHAR16   Buffer[256];
  VA_LIST  Marker;

  if (mConOut == NULL) {
    return;
  }

  VA_START (Marker, Format);
  UnicodeVSPrint (Buffer, sizeof (Buffer), Format, Marker);
  VA_END (Marker);

  mConOut->SetCursorPosition (mConOut, Column, Row);
  mConOut->OutputString (mConOut, Buffer);
}

STATIC
VOID
EmitLine (
  IN CONST CHAR16  *Text
  )
{
  if (mConOut == NULL) {
    return;
  }

  if (mLeftMargin != 0) {
    mConOut->OutputString (mConOut, mMarginString);
  }

  mConOut->OutputString (mConOut, (CHAR16 *)Text);
  mConOut->OutputString (mConOut, L"\r\n");
}

STATIC
VOID
PrintLine (
  IN CONST CHAR16  *Format,
  ...
  )
{
  CHAR16   Buffer[256];
  VA_LIST  Marker;

  VA_START (Marker, Format);
  UnicodeVSPrint (Buffer, sizeof (Buffer), Format, Marker);
  VA_END (Marker);

  EmitLine (Buffer);
}

STATIC
VOID
PrintLineDelay (
  IN CONST CHAR16  *Format,
  ...
  )
{
  CHAR16   Buffer[256];
  VA_LIST  Marker;

  VA_START (Marker, Format);
  UnicodeVSPrint (Buffer, sizeof (Buffer), Format, Marker);
  VA_END (Marker);

  EmitLine (Buffer);
  gBS->Stall (15000);
}

/**
  Check whether a character occupies two console columns.

  @param[in]  Char  The character to check.

  @retval TRUE   The character is a wide (double-column) glyph.
  @retval FALSE  The character is a narrow (single-column) glyph.
**/
STATIC
BOOLEAN
IsWideChar (
  IN CHAR16  Char
  )
{
  return (BOOLEAN)(
                   ((Char >= 0x1100) && (Char <= 0x115F)) ||
                   ((Char >= 0x2E80) && (Char <= 0x303E)) ||
                   ((Char >= 0x3041) && (Char <= 0x33FF)) ||
                   ((Char >= 0x3400) && (Char <= 0x4DBF)) ||
                   ((Char >= 0x4E00) && (Char <= 0x9FFF)) ||
                   ((Char >= 0xA000) && (Char <= 0xA4CF)) ||
                   ((Char >= 0xAC00) && (Char <= 0xD7A3)) ||
                   ((Char >= 0xF900) && (Char <= 0xFAFF)) ||
                   ((Char >= 0xFE30) && (Char <= 0xFE6F)) ||
                   ((Char >= 0xFF00) && (Char <= 0xFF60)) ||
                   ((Char >= 0xFFE0) && (Char <= 0xFFE6))
                   );
}

/**
  Pad a string with spaces up to a number of console columns.

  @param[out] Destination  Buffer receiving the padded string.
  @param[in]  Width        Number of console columns to fill.
  @param[in]  Source       String to pad.

  @return The number of characters written to Destination, excluding the
          terminating NUL.
**/
STATIC
UINTN
PadTo (
  OUT CHAR16        *Destination,
  IN  UINTN         Width,
  IN  CONST CHAR16  *Source
  )
{
  UINTN  Index;
  UINTN  Columns;
  UINTN  CharWidth;

  Index   = 0;
  Columns = 0;

  while (Source[Index] != 0) {
    CharWidth = IsWideChar (Source[Index]) ? 2 : 1;
    if ((Columns + CharWidth) > Width) {
      break;
    }

    Destination[Index] = Source[Index];
    Index++;
    Columns += CharWidth;
  }

  while (Columns < Width) {
    Destination[Index++] = L' ';
    Columns++;
  }

  Destination[Index] = 0;
  return Index;
}

/**
  Append a left-aligned field to a console line.

  @param[in,out] Buffer      Buffer receiving the line, NULL terminated.
  @param[in]     BufferChars Buffer size in characters.
  @param[in]     Offset      Current offset in Buffer.
  @param[in]     Text        Field text.
  @param[in]     Columns     Field width in console columns.
  @param[in]     RightAlign  TRUE to right-align the field text.

  @return The new offset in Buffer.
**/
STATIC
UINTN
AppendField (
  IN OUT CHAR16        *Buffer,
  IN     UINTN         BufferChars,
  IN     UINTN         Offset,
  IN     CONST CHAR16  *Text,
  IN     UINTN         Columns,
  IN     BOOLEAN       RightAlign
  )
{
  UINTN  TextWidth;
  UINTN  Used;
  UINTN  Index;
  UINTN  Pad;
  UINTN  CharWidth;

  TextWidth = 0;
  for (Index = 0; Text[Index] != 0; Index++) {
    TextWidth += IsWideChar (Text[Index]) ? 2 : 1;
  }

  if (!RightAlign && (TextWidth > Columns)) {
    TextWidth = Columns;
  }

  Pad = (TextWidth < Columns) ? (Columns - TextWidth) : 0;

  if (RightAlign) {
    while ((Pad > 0) && ((Offset + 1) < BufferChars)) {
      Buffer[Offset++] = L' ';
      Pad--;
    }
  }

  Index = 0;
  Used  = 0;
  while ((Text[Index] != 0) && ((Offset + 1) < BufferChars)) {
    CharWidth = IsWideChar (Text[Index]) ? 2 : 1;
    if ((Used + CharWidth) > TextWidth) {
      break;
    }

    Buffer[Offset++] = Text[Index++];
    Used            += CharWidth;
  }

  while ((Pad > 0) && ((Offset + 1) < BufferChars)) {
    Buffer[Offset++] = L' ';
    Pad--;
  }

  Buffer[Offset] = 0;
  return Offset;
}

/**
  Format a "label: value" pair with a column-aligned label.

  @param[out] Buffer      Buffer receiving the formatted string.
  @param[in]  BufferBytes Buffer size in bytes.
  @param[in]  Label       Label text.
  @param[in]  Value       Value text.
**/
STATIC
VOID
FormatPair (
  OUT CHAR16        *Buffer,
  IN  UINTN         BufferBytes,
  IN  CONST CHAR16  *Label,
  IN  CONST CHAR16  *Value
  )
{
  CHAR16  PaddedLabel[64];

  PadTo (PaddedLabel, 17, Label);
  UnicodeSPrint (Buffer, BufferBytes, L"%s: %s", PaddedLabel, Value);
}

STATIC
VOID
BoxTop (
  VOID
  )
{
  CHAR16  Line[192];
  UINTN   Index;

  Line[0] = BOX_TL;
  for (Index = 1; Index <= mInnerWidth; Index++) {
    Line[Index] = BOX_H;
  }

  Line[mInnerWidth + 1] = BOX_TR;
  Line[mInnerWidth + 2] = 0;
  EmitLine (Line);
}

STATIC
VOID
BoxBottom (
  VOID
  )
{
  CHAR16  Line[192];
  UINTN   Index;

  Line[0] = BOX_BL;
  for (Index = 1; Index <= mInnerWidth; Index++) {
    Line[Index] = BOX_H;
  }

  Line[mInnerWidth + 1] = BOX_BR;
  Line[mInnerWidth + 2] = 0;
  EmitLine (Line);
}

STATIC
VOID
BoxRule (
  IN CHAR16  Left,
  IN CHAR16  Right
  )
{
  CHAR16  Line[192];
  UINTN   Index;

  Line[0] = Left;
  for (Index = 1; Index <= mInnerWidth; Index++) {
    Line[Index] = BOX_H;
  }

  Line[mInnerWidth + 1] = Right;
  Line[mInnerWidth + 2] = 0;
  EmitLine (Line);
}

STATIC
VOID
BoxSep (
  IN CHAR16  Left,
  IN CHAR16  Middle,
  IN CHAR16  Right
  )
{
  CHAR16  Line[192];
  UINTN   Index;

  Line[0] = Left;
  for (Index = 1; Index <= mLeftWidth; Index++) {
    Line[Index] = BOX_H;
  }

  Line[mLeftWidth + 1] = Middle;
  for (Index = mLeftWidth + 2; Index <= mLeftWidth + 1 + mRightWidth; Index++) {
    Line[Index] = BOX_H;
  }

  Line[mLeftWidth + mRightWidth + 2] = Right;
  Line[mLeftWidth + mRightWidth + 3] = 0;
  EmitLine (Line);
}

STATIC
VOID
BoxFull (
  IN CONST CHAR16  *Text
  )
{
  CHAR16  Line[192];
  UINTN   Length;

  Line[0] = BOX_V;
  Length  = 1 + PadTo (&Line[1], mInnerWidth, Text);
  Line[Length]     = BOX_V;
  Line[Length + 1] = 0;
  EmitLine (Line);
}

STATIC
VOID
BoxTwo (
  IN CONST CHAR16  *LeftText,
  IN CONST CHAR16  *RightText
  )
{
  CHAR16  Line[256];
  UINTN   Length;

  Line[0] = BOX_V;
  Length  = 1 + PadTo (&Line[1], mLeftWidth, LeftText);
  Line[Length] = BOX_V;
  Length++;
  Length += PadTo (&Line[Length], mRightWidth, RightText);
  Line[Length]     = BOX_V;
  Line[Length + 1] = 0;
  EmitLine (Line);
}

#endif

STATIC
VOID
ConnectGraphicsConsole (
  VOID
  )
{
  EFI_STATUS  Status;
  EFI_HANDLE  *Handles;
  UINTN       HandleCount;
  UINTN       Index;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiGraphicsOutputProtocolGuid,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    return;
  }

  for (Index = 0; Index < HandleCount; Index++) {
    gBS->ConnectController (Handles[Index], NULL, NULL, TRUE);
  }

  FreePool (Handles);

  //
  // Let ConSplitter observe the GraphicsConsole child and add it to ConOut.
  //
  gBS->Stall (50000);
}

#if defined (MDE_CPU_X64)
STATIC
VOID
ConnectKeyboard (
  VOID
  )
{
  EFI_STATUS  Status;
  EFI_HANDLE  *Handles;
  UINTN       HandleCount;
  UINTN       Index;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiSioProtocolGuid,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    return;
  }

  for (Index = 0; Index < HandleCount; Index++) {
    gBS->ConnectController (Handles[Index], NULL, NULL, TRUE);
  }

  FreePool (Handles);
  gBS->Stall (50000);
}

#endif

STATIC
VOID
SetBestTextMode (
  VOID
  )
{
  UINTN  Mode;
  UINTN  MaxMode;
  UINTN  BestMode;
  UINTN  BestColumns;
  UINTN  BestRows;
  UINTN  Columns;
  UINTN  Rows;

  mColumns = 80;
  mRows    = 25;

  if (mConOut == NULL) {
    return;
  }

  BestMode    = 0;
  BestColumns = 0;
  BestRows    = 0;
  MaxMode     = (UINTN)mConOut->Mode->MaxMode;

  for (Mode = 0; Mode < MaxMode; Mode++) {
    if (EFI_ERROR (mConOut->QueryMode (mConOut, Mode, &Columns, &Rows))) {
      continue;
    }

    if ((Columns < 80) || (Rows < 25)) {
      continue;
    }

    if ((Columns > BestColumns) || ((Columns == BestColumns) && (Rows > BestRows))) {
      BestMode    = Mode;
      BestColumns = Columns;
      BestRows    = Rows;
    }
  }

  if (BestColumns != 0) {
    mConOut->SetMode (mConOut, BestMode);
  }

  Mode = (UINTN)mConOut->Mode->Mode;
  if (EFI_ERROR (mConOut->QueryMode (mConOut, Mode, &Columns, &Rows))) {
    Columns = 80;
    Rows    = 25;
  }

  mColumns = Columns;
  mRows    = Rows;

  mBoxWidth = (Columns > 100) ? 100 : Columns;
  if (mBoxWidth < 40) {
    mBoxWidth = Columns;
  }

  mInnerWidth = mBoxWidth - 2;
  mLeftWidth  = (mInnerWidth - 1) * 61 / 97;
  mRightWidth = (mInnerWidth - 1) - mLeftWidth;

  mLeftMargin = (mColumns > mBoxWidth) ? ((mColumns - mBoxWidth) / 2) : 0;
  if (mLeftMargin >= ARRAY_SIZE (mMarginString)) {
    mLeftMargin = ARRAY_SIZE (mMarginString) - 1;
  }

  for (Mode = 0; Mode < mLeftMargin; Mode++) {
    mMarginString[Mode] = L' ';
  }

  mMarginString[mLeftMargin] = 0;
}

#ifdef MOERAIN_MODERN
#include <ModernLogo.h>
#ifdef MOERAIN_THINKPAD
#define MOERAIN_MODERN_LOGO_SCALE_PERCENT  100
#else
#define MOERAIN_MODERN_LOGO_SCALE_PERCENT  70
#endif

STATIC
VOID
DrawModernScreen (
  VOID
  )
{
  EFI_GRAPHICS_OUTPUT_PROTOCOL   *Gop;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL  *Pixels;
  UINTN                          ScreenWidth;
  UINTN                          ScreenHeight;
  UINTN                          Width;
  UINTN                          Height;
  UINTN                          X;
  UINTN                          Y;
  UINTN                          SourceY;

  mConOut->EnableCursor (mConOut, FALSE);
  mConOut->SetAttribute (mConOut, EFI_LIGHTGRAY | EFI_BACKGROUND_BLACK);
  mConOut->ClearScreen (mConOut);
  if (EFI_ERROR (gBS->HandleProtocol (gST->ConsoleOutHandle, &gEfiGraphicsOutputProtocolGuid, (VOID **)&Gop)) &&
      EFI_ERROR (gBS->LocateProtocol (&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&Gop))) {
    return;
  }

  if ((Gop->Mode == NULL) || (Gop->Mode->Info == NULL)) {
    return;
  }

  ScreenWidth  = Gop->Mode->Info->HorizontalResolution;
  ScreenHeight = Gop->Mode->Info->VerticalResolution;
  // Preserve the 1280x720 canvas aspect ratio. Never stretch the pixel art.
  Width  = MIN (1280, MIN (ScreenWidth, ScreenHeight * 16 / 9));
  Width  = Width * MOERAIN_MODERN_LOGO_SCALE_PERCENT / 100;
  Height = ARRAY_SIZE (mLogoPixels) * Width / 1280;
  Width  = ARRAY_SIZE (mLogoPixels[0]) * Width / 1280;
  if ((Width == 0) || (Height == 0)) {
    return;
  }

  Pixels = AllocatePool (Width * Height * sizeof (*Pixels));
  if (Pixels == NULL) {
    return;
  }

  for (Y = 0; Y < Height; Y++) {
    SourceY = Y * ARRAY_SIZE (mLogoPixels) / Height;
    for (X = 0; X < Width; X++) {
      Pixels[Y * Width + X] = mLogoColors[mLogoPixels[SourceY][X * ARRAY_SIZE (mLogoPixels[0]) / Width]];
    }
  }

  Gop->Blt (Gop, Pixels, EfiBltBufferToVideo, 0, 0, (ScreenWidth - Width) / 2, (ScreenHeight - Height) / 2, Width, Height, 0);
  FreePool (Pixels);
}

#else
STATIC
VOID
DrawLogoTopRight (
  VOID
  )
{
  EFI_STATUS                    Status;
  EFI_GRAPHICS_OUTPUT_PROTOCOL  *GraphicsOutput;
  UINTN                         HorizontalResolution;
  UINTN                         VerticalResolution;
  UINTN                         LogoX;
  UINTN                         LogoY;

  Status = gBS->LocateProtocol (
                  &gEfiGraphicsOutputProtocolGuid,
                  NULL,
                  (VOID **)&GraphicsOutput
                  );
  if (EFI_ERROR (Status) || (GraphicsOutput == NULL) || (GraphicsOutput->Mode == NULL)) {
    return;
  }

  HorizontalResolution = GraphicsOutput->Mode->Info->HorizontalResolution;
  VerticalResolution   = GraphicsOutput->Mode->Info->VerticalResolution;

  LogoX = 16;
  if (HorizontalResolution > (MOERAIN_EPA_LOGO_WIDTH + 16)) {
    LogoX = HorizontalResolution - MOERAIN_EPA_LOGO_WIDTH - 16;
  }

  LogoY = 16;
  if (VerticalResolution < (MOERAIN_EPA_LOGO_HEIGHT + 16)) {
    LogoY = 0;
  }

  GraphicsOutput->Blt (
                     GraphicsOutput,
                     (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)mEpaLogoPixels,
                     EfiBltBufferToVideo,
                     0,
                     0,
                     LogoX,
                     LogoY,
                     MOERAIN_EPA_LOGO_WIDTH,
                     MOERAIN_EPA_LOGO_HEIGHT,
                     MOERAIN_EPA_LOGO_WIDTH * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL)
                     );
}

STATIC
MOERAIN_IDE_DEVICE *
FindIdeDevice (
  IN MOERAIN_HARDWARE_INFO  *Info,
  IN UINTN                  Controller,
  IN UINT8                  Channel,
  IN UINT8                  Device
  )
{
  UINTN  Index;

  for (Index = 0; Index < Info->IdeCount; Index++) {
    if ((Info->Ide[Index].Controller == Controller) && (Info->Ide[Index].Channel == Channel) &&
        ((Controller != 0) || (Info->Ide[Index].Device == Device))) {
      return &Info->Ide[Index];
    }
  }

  return NULL;
}

#endif

STATIC
BOOLEAN
PollKey (
  IN  UINTN    TimeoutMs,
  OUT UINT16   *ScanCode
  )
{
  UINTN          Elapsed;
  EFI_INPUT_KEY  Key;

  if (ScanCode != NULL) {
    *ScanCode = 0;
  }

  if ((gST == NULL) || (gST->ConIn == NULL)) {
    gBS->Stall (TimeoutMs * 1000);
    return FALSE;
  }

  Elapsed = 0;
  while (Elapsed < TimeoutMs) {
    if (!EFI_ERROR (gST->ConIn->ReadKeyStroke (gST->ConIn, &Key))) {
      if (ScanCode != NULL) {
        *ScanCode = Key.ScanCode;
      }

      return TRUE;
    }

    gBS->Stall (10000);
    Elapsed += 10;
  }

  return FALSE;
}

STATIC
BOOLEAN
LaunchApplication (
  IN EFI_GUID  *ApplicationGuid
  )
{
  EFI_STATUS                     Status;
  EFI_HANDLE                     *Handles;
  UINTN                          HandleCount;
  UINTN                          Index;
  EFI_FIRMWARE_VOLUME2_PROTOCOL  *FirmwareVolume;
  MEDIA_FW_VOL_FILEPATH_DEVICE_PATH  FileNode;
  EFI_DEVICE_PATH_PROTOCOL           *ImagePath;
  VOID                           *Buffer;
  UINTN                          BufferSize;
  UINT32                         AuthenticationStatus;
  EFI_HANDLE                     ImageHandle;
  UINTN                          ExitDataSize;
  CHAR16                         *ExitData;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiFirmwareVolume2ProtocolGuid,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    return FALSE;
  }

  for (Index = 0; Index < HandleCount; Index++) {
    Status = gBS->OpenProtocol (
                    Handles[Index],
                    &gEfiFirmwareVolume2ProtocolGuid,
                    (VOID **)&FirmwareVolume,
                    gImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                    );
    if (EFI_ERROR (Status)) {
      continue;
    }

    Buffer       = NULL;
    BufferSize   = 0;
    AuthenticationStatus = 0;
    Status       = FirmwareVolume->ReadSection (
                                     FirmwareVolume,
                                     ApplicationGuid,
                                     EFI_SECTION_PE32,
                                     0,
                                     &Buffer,
                                     &BufferSize,
                                     &AuthenticationStatus
                                     );
    gBS->CloseProtocol (Handles[Index], &gEfiFirmwareVolume2ProtocolGuid, gImageHandle, NULL);

    if (EFI_ERROR (Status) || (Buffer == NULL)) {
      if (Buffer != NULL) {
        FreePool (Buffer);
      }

      continue;
    }

    // BootManagerMenu compares its own loaded image path with each Boot####.
    // A buffer-only load gives it a zero-length path that matches every entry.
    FileNode.Header.Type    = MEDIA_DEVICE_PATH;
    FileNode.Header.SubType = MEDIA_PIWG_FW_FILE_DP;
    SetDevicePathNodeLength (&FileNode.Header, sizeof (FileNode));
    CopyGuid (&FileNode.FvFileName, ApplicationGuid);
    ImagePath = AppendDevicePathNode (DevicePathFromHandle (Handles[Index]), &FileNode.Header);
    if (ImagePath == NULL) {
      FreePool (Buffer);
      continue;
    }

    ImageHandle = NULL;
    Status      = gBS->LoadImage (TRUE, gImageHandle, ImagePath, Buffer, BufferSize, &ImageHandle);
    FreePool (ImagePath);
    FreePool (Buffer);
    if (EFI_ERROR (Status) || (ImageHandle == NULL)) {
      continue;
    }

    ExitDataSize = 0;
    ExitData     = NULL;
    gBS->StartImage (ImageHandle, &ExitDataSize, &ExitData);
    if (ExitData != NULL) {
      FreePool (ExitData);
    }

    FreePool (Handles);
    return TRUE;
  }

  FreePool (Handles);
  return FALSE;
}

#ifndef MOERAIN_MODERN
STATIC
VOID
DrawAwardScreen (
  IN MOERAIN_HARDWARE_INFO  *Info
  )
{
  UINTN                Pad;
  UINTN                Step;
  UINTN                Controller;
  UINTN                Row;
  UINTN                Footer;
  UINT8                Port;
  UINT64               MemoryValue;
  MOERAIN_IDE_DEVICE   *Ide;

  ClearScreen (EFI_TEXT_ATTR (EFI_LIGHTGRAY, EFI_BLACK));

  Pad = 0;

  PrintAt (
    Pad,
    0,
    L"%s %s (Powered by EDK II), 能源之星合作伙伴",
    MOERAIN_PRODUCT,
    MOERAIN_VERSION
    );
  PrintAt (Pad, 1, L"版权所有 (C) 2020-2026, %s", MOERAIN_VENDOR);
  PrintAt (Pad, 3, L"%s  %s %s", MOERAIN_VENDOR, MOERAIN_PRODUCT, MOERAIN_VERSION);

  if (StrStr (Info->CpuShort, L"CPU") != NULL) {
    PrintAt (Pad, 5, L"%s @ %uMHz", Info->CpuShort, Info->CpuMhz);
  } else {
    PrintAt (Pad, 5, L"%s CPU @ %uMHz", Info->CpuShort, Info->CpuMhz);
  }

  PrintAt (Pad, 7, L"内存测试 :            ");
  for (Step = 1; Step <= 20; Step++) {
    MemoryValue = ((UINT64)Info->TotalMemoryKb * Step) / 20;
    PrintAt (Pad + 11, 7, L"%10Lu", MemoryValue);
    gBS->Stall (15000);
  }

  PrintAt (Pad, 7, L"内存测试 : %LuK 正常", (UINT64)Info->TotalMemoryKb);

  PrintAt (Pad, 9, L"MoeRain 即插即用 BIOS 扩展 v1.0A");
  PrintAt (Pad, 10, L"版权所有 (C) 2020-2026, %s", MOERAIN_VENDOR);

  Footer = 18;
  if (!Info->HasIde && (Info->AhciCount != 0)) {
    PrintAt (Pad, 12, L"正在检测 SATA 设备 (AHCI)......");
    gBS->Stall (250000);
    Row = 13;
    for (Controller = 1; Controller <= Info->AhciCount; Controller++) {
      for (Port = 0; Port < 32; Port++) {
        if ((Info->PortsImplemented[Controller - 1] & (1U << Port)) == 0) {
          continue;
        }

        // Reserve the setup prompt and BIOS ID even on an 80x25 console.
        if (Row + 3 >= mRows) {
          gBS->Stall (750000);
          while (Row > 13) {
            PrintAt (Pad, --Row, L"%60s", L"");
          }
        }

        Ide = FindIdeDevice (Info, Controller, Port, 0);
        PrintAt (Pad, Row++, (Info->AhciCount == 1) ? L"SATA %u : %s" : L"SATA %u : %s  [AHCI %u]",
                 Port, (Ide != NULL) ? Ide->Model : L"无", Controller);
      }
    }

    Footer = MAX (Footer, Row + 1);
  } else {
    PrintAt (Pad, 12, L"正在检测 IDE 主盘......");
    gBS->Stall (250000);

    Ide = FindIdeDevice (Info, 0, 0, 0);
    PrintAt (Pad, 13, L"主 IDE 主盘 : %s", (Ide != NULL) ? Ide->Model : L"无");
    Ide = FindIdeDevice (Info, 0, 0, 1);
    PrintAt (Pad, 14, L"主 IDE 从盘 : %s", (Ide != NULL) ? Ide->Model : L"无");
    Ide = FindIdeDevice (Info, 0, 1, 0);
    PrintAt (Pad, 15, L"从 IDE 主盘 : %s", (Ide != NULL) ? Ide->Model : L"无");
    Ide = FindIdeDevice (Info, 0, 1, 1);
    PrintAt (Pad, 16, L"从 IDE 从盘 : %s", (Ide != NULL) ? Ide->Model : L"无");
  }

  SetColor (EFI_TEXT_ATTR (EFI_YELLOW, EFI_BLACK));
  PrintAt (Pad, Footer, L"按 DEL 或 F2 进入 SETUP");
  SetColor (EFI_TEXT_ATTR (EFI_LIGHTGRAY, EFI_BLACK));

  PrintAt (Pad, Footer + 1, L"%s-QEMU-EFI-2A69KZ1DC-00", Info->BiosDate);

  DrawLogoTopRight ();
}

STATIC
CONST CHAR16 *
PciClassName (
  IN UINT8  BaseClass,
  IN UINT8  SubClass
  )
{
  switch (BaseClass) {
    case 0x01:
      if (SubClass == 0x01) {
        return L"RAID/IDE Controller";
      }

      if (SubClass == 0x06) {
        return L"RAID/SATA Controller";
      }

      return L"SCSI Controller";

    case 0x02:
      return L"Ethernet Controller";

    case 0x03:
      return L"Display Controller";

    case 0x04:
      return L"Multimedia Device";

    case 0x05:
      return L"Memory Controller";

    case 0x06:
      if (SubClass == 0x00) {
        return L"Host Bridge";
      }

      if (SubClass == 0x01) {
        return L"ISA Bridge";
      }

      if (SubClass == 0x04) {
        return L"PCI Bridge";
      }

      return L"Bridge Device";

    case 0x07:
      return L"Serial Controller";

    case 0x08:
      return L"System Peripheral";

    case 0x09:
      return L"Input Device";

    case 0x0A:
      return L"Docking Station";

    case 0x0B:
      return L"Processor";

    case 0x0C:
      if (SubClass == 0x03) {
        return L"USB Controller";
      }

      return L"Serial Bus Controller";

    case 0x0D:
      return L"Wireless Controller";

    case 0x0E:
      return L"Intelligent I/O";

    case 0x0F:
      return L"Satellite Controller";

    case 0x10:
      return L"Encryption Controller";

    case 0x11:
      return L"Signal Processing";

    default:
      return L"PCI Device";
  }
}

STATIC
CONST CHAR16 *
PciListingClassName (
  IN UINT8  BaseClass,
  IN UINT8  SubClass
  )
{
  if ((BaseClass == 0x01) && (SubClass == 0x01)) {
    return L"IDE Controller";
  }

  if ((BaseClass == 0x03) && (SubClass == 0x00)) {
    return L"VGA Controller";
  }

  if ((BaseClass == 0x06) && (SubClass == 0x04)) {
    return L"PCI Bridge";
  }

  return PciClassName (BaseClass, SubClass);
}

STATIC
VOID
PciFriendlyName (
  IN  MOERAIN_PCI_DEVICE  *Pci,
  OUT CHAR16              *Name,
  IN  UINTN               NameBytes
  )
{
  CONST CHAR16  *Class;

  Class = PciClassName (Pci->BaseClass, Pci->SubClass);
  if ((Pci->Bus == 0) && (Pci->Device < 2)) {
    UnicodeSPrint (Name, NameBytes, L"PCI Onboard %s", Class);
  } else if ((Pci->Irq == 0) || (Pci->Irq == 0xFF)) {
    UnicodeSPrint (Name, NameBytes, L"PCI Slot %u %s", Pci->Device, Class);
  } else {
    UnicodeSPrint (
      Name,
      NameBytes,
      L"PCI Slot %u %s, IRQ%u",
      Pci->Device,
      Class,
      Pci->Irq
      );
  }
}

STATIC
VOID
DrawAmiScreen (
  IN MOERAIN_HARDWARE_INFO  *Info
  )
{
  CHAR16               Left[128];
  CHAR16               Right[128];
  CHAR16               Line[256];
  CHAR16               DramLine[128];
  CHAR16               Temp[32];
  CHAR16               SizeBuffer[32];
  CHAR16               BlockBuffer[32];
  CHAR16               Name[96];
  UINTN                Index;
  UINTN                Offset;
  UINTN                Shown;
  CONST CHAR16         *SizeText;
  CONST CHAR16         *LbaText;
  CONST CHAR16         *Bit32Text;
  CONST CHAR16         *BlockText;
  CONST CHAR16         *TypeText;
  MOERAIN_IDE_DEVICE   *Ide;

  ClearScreen (EFI_TEXT_ATTR (EFI_LIGHTGRAY, EFI_BLACK));

  BoxTop ();
  SetColor (EFI_TEXT_ATTR (EFI_WHITE, EFI_BLACK));
  BoxFull (L"MoeRain 系统配置 (C) 2020-2026, MoeRain Software Developments,");
  BoxFull (L"MoeRain EFI Loader - 基于 EDK II");
  SetColor (EFI_TEXT_ATTR (EFI_LIGHTGRAY, EFI_BLACK));
  BoxSep (BOX_ML, BOX_TD, BOX_MR);

  FormatPair (Left, sizeof (Left), L"主处理器", Info->CpuShort);
  UnicodeSPrint (Temp, sizeof (Temp), L"%uKB", 640);
  FormatPair (Right, sizeof (Right), L"基本内存", Temp);
  BoxTwo (Left, Right);

  FormatPair (Left, sizeof (Left), L"数学处理器", L"内置");
  UnicodeSPrint (Temp, sizeof (Temp), L"%uKB", Info->ExtendedMemoryKb);
  FormatPair (Right, sizeof (Right), L"扩展内存", Temp);
  BoxTwo (Left, Right);

  SizeText = Info->FloppyPresent ? L"1.44 MB 3.5\"" : L"无";
  FormatPair (Left, sizeof (Left), L"软驱 A", SizeText);
  FormatPair (Right, sizeof (Right), L"显示类型", L"VGA/EGA");
  BoxTwo (Left, Right);

  FormatPair (Left, sizeof (Left), L"软驱 B", L"无");
  FormatPair (Right, sizeof (Right), L"串行端口", Info->SerialPorts);
  BoxTwo (Left, Right);

  FormatPair (Left, sizeof (Left), L"EFI/BIOS 日期", Info->BiosDate);
  FormatPair (Right, sizeof (Right), L"并行端口", Info->ParallelPorts);
  BoxTwo (Left, Right);

  UnicodeSPrint (Temp, sizeof (Temp), L"%uMHz", Info->CpuMhz);
  FormatPair (Left, sizeof (Left), L"处理器频率", Temp);
  FormatPair (Right, sizeof (Right), L"固件", L"EDKII EFI");
  BoxTwo (Left, Right);

  BoxSep (BOX_ML, BOX_BU, BOX_MR);

  BoxFull (L"ATA(PI) 设备列表  Type     Size      LBA   32Bit  Block  PIO");
  BoxFull (L"                               Mode   Mode   Mode   Mode");

  for (Index = 0; Index < Info->IdeCount; Index++) {
    Ide = &Info->Ide[Index];
    if (Ide->Controller != 0) {
      UnicodeSPrint (Left, sizeof (Left), L"SATA %u", Ide->Channel);
    } else if ((Ide->Channel == 0) && (Ide->Device == 0)) {
      UnicodeSPrint (Left, sizeof (Left), L"Primary Master");
    } else if ((Ide->Channel == 0) && (Ide->Device == 1)) {
      UnicodeSPrint (Left, sizeof (Left), L"Primary Slave");
    } else if ((Ide->Channel == 1) && (Ide->Device == 0)) {
      UnicodeSPrint (Left, sizeof (Left), L"Secondary Master");
    } else if ((Ide->Channel == 1) && (Ide->Device == 1)) {
      UnicodeSPrint (Left, sizeof (Left), L"Secondary Slave");
    } else {
      UnicodeSPrint (Left, sizeof (Left), L"Port %u Dev %u", Ide->Channel, Ide->Device);
    }

    TypeText = Ide->Atapi ? L"ATAPI 光驱" : L"硬盘";
    if (Ide->Atapi || (Ide->SizeMb == 0)) {
      SizeText = L"";
    } else {
      UnicodeSPrint (SizeBuffer, sizeof (SizeBuffer), L"%LuMB", Ide->SizeMb);
      SizeText = SizeBuffer;
    }

    LbaText   = Ide->Atapi ? L"" : (Ide->Lba ? L"LBA" : L"CHS");
    Bit32Text = Ide->Atapi ? L"" : (Ide->Bit32 ? L"On" : L"Off");
    if (Ide->Atapi || (Ide->MultiSector == 0)) {
      BlockText = L"";
    } else {
      UnicodeSPrint (BlockBuffer, sizeof (BlockBuffer), L"%uSec", Ide->MultiSector);
      BlockText = BlockBuffer;
    }

    Offset = 0;
    Line[0] = 0;
    Offset = AppendField (Line, ARRAY_SIZE (Line), Offset, Left, 18, FALSE);
    Offset = AppendField (Line, ARRAY_SIZE (Line), Offset, TypeText, 14, FALSE);
    Offset = AppendField (Line, ARRAY_SIZE (Line), Offset, SizeText, 8, TRUE);
    Offset = AppendField (Line, ARRAY_SIZE (Line), Offset, LbaText, 7, TRUE);
    Offset = AppendField (Line, ARRAY_SIZE (Line), Offset, Bit32Text, 6, TRUE);
    Offset = AppendField (Line, ARRAY_SIZE (Line), Offset, BlockText, 7, TRUE);
    UnicodeSPrint (&Line[Offset], sizeof (Line) - Offset * sizeof (CHAR16), L"%3u", Ide->PioMode);
    BoxFull (Line);
  }

  BoxRule (BOX_ML, BOX_MR);
  BoxFull (L"PCI 设备:");

  Shown = 0;
  for (Index = 0; (Index < Info->PciCount) && (Shown < 12); Index++) {
    PciFriendlyName (&Info->Pci[Index], Name, sizeof (Name));
    BoxFull (Name);
    Shown++;
  }

  BoxBottom ();
  PrintLineDelay (L"             DRB0    DRB1    DRB2    DRB3    DRB4    DRB5");
  StrCpyS (DramLine, ARRAY_SIZE (DramLine), L"SDRAM     ");
  for (Index = 0; Index < 6; Index++) {
    if (Index < Info->DimmCount) {
      UnicodeSPrint (Temp, sizeof (Temp), L"  %4uM", Info->DimmMb[Index]);
    } else {
      StrCpyS (Temp, ARRAY_SIZE (Temp), L"      -");
    }

    StrCatS (DramLine, ARRAY_SIZE (DramLine), Temp);
  }

  PrintLineDelay (L"%s", DramLine);
  PrintLine (L"");

  if (Info->FloppyPresent) {
    PrintLineDelay (L"正在从软盘搜索引导记录..");
  } else if (Info->IdeCount != 0) {
    PrintLineDelay (L"正在从硬盘搜索引导记录..");
  } else {
    PrintLineDelay (L"正在从网络搜索引导记录..");
  }

  PrintLineDelay (L"正在初始化即插即用卡...");
  PrintLineDelay (L"  PNP 初始化完成");
  PrintLineDelay (L"  PCI 设备列表 ...");
  PrintLineDelay (L"  Bus No.  Device No.  Func No.  Vendor ID  Device ID  Device Class");
  PrintLineDelay (L"  ---------------------------------------------------------------");

  for (Index = 0; Index < Info->PciCount; Index++) {
    UnicodeSPrint (
      Line,
      sizeof (Line),
      L"%5d %10d %11d %10x %10x      %s",
      Info->Pci[Index].Bus,
      Info->Pci[Index].Device,
      Info->Pci[Index].Function,
      Info->Pci[Index].VendorId,
      Info->Pci[Index].DeviceId,
      PciListingClassName (Info->Pci[Index].BaseClass, Info->Pci[Index].SubClass)
      );
    PrintLineDelay (L"%s", Line);
  }

  PrintLine (L"");
  PrintLine (L"按 ESC 进入启动菜单，按其他任意键继续...");
}

#endif

EFI_STATUS
EFIAPI
MoeRainBootSplashEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
#ifndef MOERAIN_MODERN
  MOERAIN_HARDWARE_INFO  Info;
#endif
  UINT16                 ScanCode;

  if ((gST == NULL) || (gST->ConOut == NULL)) {
    return EFI_SUCCESS;
  }

  mConOut = gST->ConOut;
  ConnectGraphicsConsole ();
#if defined (MDE_CPU_X64)
  ConnectKeyboard ();
#endif
  SetBestTextMode ();

#ifdef MOERAIN_MODERN
  DrawModernScreen ();
#ifdef MOERAIN_THINKPAD
  mConOut->SetCursorPosition (mConOut, (mColumns - 45) / 2, mRows - 4);
  mConOut->OutputString (mConOut, L"MoeRain DUET    F1: 固件设置    F12: 启动菜单");
#endif
  if (PollKey (4000, &ScanCode)) {
#ifdef MOERAIN_THINKPAD
    if (ScanCode == SCAN_F1) {
      ScanCode = SCAN_F2;
    } else if (ScanCode == SCAN_F12) {
      ScanCode = SCAN_ESC;
    }

#endif
    if ((ScanCode == SCAN_DELETE) || (ScanCode == SCAN_F2)) {
      LaunchApplication (&mUiAppGuid);
    } else if (ScanCode == SCAN_ESC) {
      LaunchApplication (&mBootManagerMenuGuid);
    }
  }
#else
  MoeRainCollectHardware (&Info);

  DrawAwardScreen (&Info);
  if (PollKey (5000, &ScanCode) &&
      ((ScanCode == SCAN_DELETE) || (ScanCode == SCAN_F2)))
  {
    if (LaunchApplication (&mUiAppGuid)) {
      return EFI_SUCCESS;
    }

    PrintAt (0, 18, L"SETUP 不可用，继续启动...");
    gBS->Stall (500000);
  }

  DrawAmiScreen (&Info);
  if (PollKey (6000, &ScanCode) && (ScanCode == SCAN_ESC)) {
    if (LaunchApplication (&mBootManagerMenuGuid)) {
      return EFI_SUCCESS;
    }

    PrintLine (L"启动菜单不可用，继续启动...");
    gBS->Stall (1000000);
  }
#endif

  return EFI_SUCCESS;
}
