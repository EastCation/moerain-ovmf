/** @file
  Award/AMI style POST splash for the MoeRain EFI Loader.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "MoeRainHardware.h"
#include "MoeRainEpaLogo.h"

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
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

STATIC
VOID
PadTo (
  OUT CHAR16        *Destination,
  IN  UINTN         Width,
  IN  CONST CHAR16  *Source
  )
{
  UINTN  Index;

  Index = 0;
  while ((Index < Width) && (Source[Index] != 0)) {
    Destination[Index] = Source[Index];
    Index++;
  }

  while (Index < Width) {
    Destination[Index++] = L' ';
  }

  Destination[Width] = 0;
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

  Line[0] = BOX_V;
  PadTo (&Line[1], mInnerWidth, Text);
  Line[mInnerWidth + 1] = BOX_V;
  Line[mInnerWidth + 2] = 0;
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

  Line[0] = BOX_V;
  PadTo (&Line[1], mLeftWidth, LeftText);
  Line[mLeftWidth + 1] = BOX_V;
  PadTo (&Line[mLeftWidth + 2], mRightWidth, RightText);
  Line[mLeftWidth + mRightWidth + 2] = BOX_V;
  Line[mLeftWidth + mRightWidth + 3] = 0;
  EmitLine (Line);
}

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
  IN UINT8                  Channel,
  IN UINT8                  Device
  )
{
  UINTN  Index;

  for (Index = 0; Index < Info->IdeCount; Index++) {
    if ((Info->Ide[Index].Channel == Channel) && (Info->Ide[Index].Device == Device)) {
      return &Info->Ide[Index];
    }
  }

  return NULL;
}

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

    ImageHandle = NULL;
    Status      = gBS->LoadImage (TRUE, gImageHandle, NULL, Buffer, BufferSize, &ImageHandle);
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

STATIC
VOID
DrawAwardScreen (
  IN MOERAIN_HARDWARE_INFO  *Info
  )
{
  UINTN                Pad;
  UINTN                Step;
  UINT64               MemoryValue;
  MOERAIN_IDE_DEVICE   *Ide;

  ClearScreen (EFI_TEXT_ATTR (EFI_LIGHTGRAY, EFI_BLACK));

  Pad = 0;

  PrintAt (
    Pad,
    0,
    L"%s %s (Powered by EDK II), An Energy Star Ally",
    MOERAIN_PRODUCT,
    MOERAIN_VERSION
    );
  PrintAt (Pad, 1, L"Copyright (C) 2020-2026, %s", MOERAIN_VENDOR);
  PrintAt (Pad, 3, L"%s  %s %s", MOERAIN_VENDOR, MOERAIN_PRODUCT, MOERAIN_VERSION);

  if (StrStr (Info->CpuShort, L"CPU") != NULL) {
    PrintAt (Pad, 5, L"%s at %uMHz", Info->CpuShort, Info->CpuMhz);
  } else {
    PrintAt (Pad, 5, L"%s CPU at %uMHz", Info->CpuShort, Info->CpuMhz);
  }

  PrintAt (Pad, 7, L"Memory Test :            ");
  for (Step = 1; Step <= 20; Step++) {
    MemoryValue = ((UINT64)Info->TotalMemoryKb * Step) / 20;
    PrintAt (Pad + 14, 7, L"%10Lu", MemoryValue);
    gBS->Stall (15000);
  }

  PrintAt (Pad, 7, L"Memory Test : %LuK OK", (UINT64)Info->TotalMemoryKb);

  PrintAt (Pad, 9, L"MoeRain Plug and Play BIOS Extension v1.0A");
  PrintAt (Pad, 10, L"Copyright (C) 2020-2026, %s", MOERAIN_VENDOR);

  PrintAt (Pad, 12, L"Detecting IDE Primary Master......");
  gBS->Stall (250000);

  Ide = FindIdeDevice (Info, 0, 0);
  PrintAt (Pad, 13, L"Primary Master : %s", (Ide != NULL) ? Ide->Model : L"None");
  Ide = FindIdeDevice (Info, 0, 1);
  PrintAt (Pad, 14, L"Primary Slave  : %s", (Ide != NULL) ? Ide->Model : L"None");
  Ide = FindIdeDevice (Info, 1, 0);
  PrintAt (Pad, 15, L"Secondary Master : %s", (Ide != NULL) ? Ide->Model : L"None");
  Ide = FindIdeDevice (Info, 1, 1);
  PrintAt (Pad, 16, L"Secondary Slave  : %s", (Ide != NULL) ? Ide->Model : L"None");

  SetColor (EFI_TEXT_ATTR (EFI_YELLOW, EFI_BLACK));
  PrintAt (Pad, 18, L"Press DEL or F2 to enter SETUP");
  SetColor (EFI_TEXT_ATTR (EFI_LIGHTGRAY, EFI_BLACK));

  PrintAt (Pad, 19, L"%s-QEMU-EFI-2A69KZ1DC-00", Info->BiosDate);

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
  BoxFull (L"MoeRain System Configuration (C) 2020-2026, MoeRain Software Developments,");
  BoxFull (L"MoeRain EFI Loader - Powered by EDK II");
  SetColor (EFI_TEXT_ATTR (EFI_LIGHTGRAY, EFI_BLACK));
  BoxSep (BOX_ML, BOX_TD, BOX_MR);

  UnicodeSPrint (Left, sizeof (Left), L"%-17s: %s", L"Main Processor", Info->CpuShort);
  UnicodeSPrint (Right, sizeof (Right), L"%-17s: %uKB", L"Base Memory Size", 640);
  BoxTwo (Left, Right);

  UnicodeSPrint (Left, sizeof (Left), L"%-17s: %s", L"Math Processor", L"Built-In");
  UnicodeSPrint (Right, sizeof (Right), L"%-17s: %uKB", L"Ext. Memory Size", Info->ExtendedMemoryKb);
  BoxTwo (Left, Right);

  SizeText = Info->FloppyPresent ? L"1.44 MB 3.5\"" : L"None";
  UnicodeSPrint (Left, sizeof (Left), L"%-17s: %s", L"Floppy Drive A", SizeText);
  UnicodeSPrint (Right, sizeof (Right), L"%-17s: %s", L"Display Type", L"VGA/EGA");
  BoxTwo (Left, Right);

  UnicodeSPrint (Left, sizeof (Left), L"%-17s: %s", L"Floppy Drive B", L"None");
  UnicodeSPrint (Right, sizeof (Right), L"%-17s: %s", L"Serial Port(s)", Info->SerialPorts);
  BoxTwo (Left, Right);

  UnicodeSPrint (Left, sizeof (Left), L"%-17s: %s", L"EFI/BIOS Date", Info->BiosDate);
  UnicodeSPrint (Right, sizeof (Right), L"%-17s: %s", L"Parallel Port(s)", Info->ParallelPorts);
  BoxTwo (Left, Right);

  UnicodeSPrint (Left, sizeof (Left), L"%-17s: %uMHz", L"Processor Clock", Info->CpuMhz);
  UnicodeSPrint (Right, sizeof (Right), L"%-17s: %s", L"Firmware", L"EDKII EFI");
  BoxTwo (Left, Right);

  BoxSep (BOX_ML, BOX_BU, BOX_MR);

  BoxFull (L"ATA(PI) Device(s) Type     Size      LBA   32Bit  Block  PIO");
  BoxFull (L"                               Mode   Mode   Mode   Mode");

  for (Index = 0; Index < Info->IdeCount; Index++) {
    Ide = &Info->Ide[Index];
    if ((Ide->Channel == 0) && (Ide->Device == 0)) {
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

    TypeText = Ide->Atapi ? L"ATAPI CDROM" : L"Hard Disk";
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

    UnicodeSPrint (
      Line,
      sizeof (Line),
      L"%-17s %-12s %7s %6s %5s %6s %3u",
      Left,
      TypeText,
      SizeText,
      LbaText,
      Bit32Text,
      BlockText,
      Ide->PioMode
      );
    BoxFull (Line);
  }

  BoxRule (BOX_ML, BOX_MR);
  BoxFull (L"PCI Devices:");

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
    PrintLineDelay (L"Searching for Boot Record from Floppy..");
  } else if (Info->IdeCount != 0) {
    PrintLineDelay (L"Searching for Boot Record from Hard Disk..");
  } else {
    PrintLineDelay (L"Searching for Boot Record from Network..");
  }

  PrintLineDelay (L"Initializing Plug and Play Cards...");
  PrintLineDelay (L"  PNP Init Completed");
  PrintLineDelay (L"  PCI Device Listing ...");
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
  PrintLine (L"Press ESC for Boot Menu, any other key to continue...");
}

EFI_STATUS
EFIAPI
MoeRainBootSplashEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  MOERAIN_HARDWARE_INFO  Info;
  UINT16                 ScanCode;

  if ((gST == NULL) || (gST->ConOut == NULL)) {
    return EFI_SUCCESS;
  }

  mConOut = gST->ConOut;
  ConnectGraphicsConsole ();
  ConnectKeyboard ();
  SetBestTextMode ();

  MoeRainCollectHardware (&Info);

  DrawAwardScreen (&Info);
  if (PollKey (5000, &ScanCode) &&
      ((ScanCode == SCAN_DELETE) || (ScanCode == SCAN_F2)))
  {
    if (LaunchApplication (&mUiAppGuid)) {
      return EFI_SUCCESS;
    }

    PrintAt (0, 18, L"SETUP is not available, continuing...");
    gBS->Stall (500000);
  }

  DrawAmiScreen (&Info);
  if (PollKey (6000, &ScanCode) && (ScanCode == SCAN_ESC)) {
    if (LaunchApplication (&mBootManagerMenuGuid)) {
      return EFI_SUCCESS;
    }

    PrintLine (L"Boot Menu is not available, continuing...");
    gBS->Stall (1000000);
  }

  return EFI_SUCCESS;
}

