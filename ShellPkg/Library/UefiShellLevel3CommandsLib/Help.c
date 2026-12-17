/** @file
  Main file for Help shell level 3 function.

  Copyright (c) 2009 - 2018, Intel Corporation. All rights reserved. <BR>
  Copyright (c) 2014, ARM Limited. All rights reserved. <BR>
  (C) Copyright 2015 Hewlett-Packard Development Company, L.P.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include "UefiShellLevel3CommandsLib.h"

#include <Library/ShellLib.h>
#include <Library/HandleParsingLib.h>

#include <Protocol/ShellDynamicCommand.h>
#include <Library/MoeRainLanguage.h>

// Short descriptions for the command index. Keep the complete man pages
// available for explicit requests and defer unknown commands to their owner.
STATIC CONST struct {
  CONST CHAR16  *Name;
  CONST CHAR16  *Summary;
} mChineseIndex[] = {
  { L"alias",         L"查看、创建或删除命令别名。" },
  { L"attrib",        L"查看或更改文件和目录属性。" },
  { L"bcfg",          L"查看或编辑固件启动项和驱动程序加载顺序。" },
  { L"cd",            L"显示或切换当前目录。" },
  { L"cls",           L"清屏并可更改控制台颜色。" },
  { L"comp",          L"比较两个文件的内容。" },
  { L"connect",       L"将驱动程序连接到控制器。" },
  { L"cp",            L"复制文件或目录。" },
  { L"cxl",           L"查看 CXL 设备信息。" },
  { L"date",          L"查看或设置系统日期。" },
  { L"dblk",          L"显示块设备中的数据。" },
  { L"devices",       L"列出由 UEFI 驱动程序管理的设备。" },
  { L"devtree",       L"显示设备树。" },
  { L"dh",            L"查看句柄及其支持的协议。" },
  { L"disconnect",    L"断开驱动程序与控制器的连接。" },
  { L"dmem",          L"显示内存内容。" },
  { L"dmpstore",      L"查看、导出、加载或删除 UEFI 变量。" },
  { L"drivers",       L"列出已加载的 UEFI 驱动程序。" },
  { L"drvcfg",        L"配置驱动程序。" },
  { L"drvdiag",       L"运行驱动程序诊断。" },
  { L"echo",          L"显示消息或控制脚本命令回显。" },
  { L"edit",          L"编辑文本文件。" },
  { L"eficompress",   L"使用 EFI 压缩算法压缩文件。" },
  { L"efidecompress", L"解压 EFI 压缩文件。" },
  { L"else",          L"指定 if 条件不成立时执行的命令。" },
  { L"endfor",        L"结束 for 循环。" },
  { L"endif",         L"结束 if 条件语句。" },
  { L"exit",          L"退出当前脚本或 Shell。" },
  { L"for",           L"开始循环。" },
  { L"getmtc",        L"显示启动服务的单调计数值。" },
  { L"goto",          L"跳转到脚本中的指定标签。" },
  { L"help",          L"列出命令或显示指定命令的帮助。" },
  { L"hexedit",       L"以十六进制编辑文件、内存或磁盘。" },
  { L"if",            L"根据条件执行命令。" },
  { L"ifconfig",      L"查看或设置 IPv4 网络参数。" },
  { L"ifconfig6",     L"查看或设置 IPv6 网络参数。" },
  { L"load",          L"加载 UEFI 驱动程序。" },
  { L"loadpcirom",    L"加载 PCI 扩展 ROM 中的驱动程序。" },
  { L"ls",            L"列出目录内容或文件信息。" },
  { L"map",           L"显示或设置设备和文件系统映射。" },
  { L"memmap",        L"显示系统内存映射。" },
  { L"mkdir",         L"创建目录。" },
  { L"mm",            L"查看或修改内存、I/O 或 PCI 配置空间。" },
  { L"mode",          L"查看或设置控制台显示模式。" },
  { L"mv",            L"移动文件或目录。" },
  { L"openinfo",      L"显示句柄上已打开的协议信息。" },
  { L"parse",         L"从标准格式输出文件中提取数据。" },
  { L"pause",         L"暂停脚本并等待按键。" },
  { L"pci",           L"显示 PCI 设备及配置信息。" },
  { L"ping",          L"测试 IPv4 网络连接。" },
  { L"ping6",         L"测试 IPv6 网络连接。" },
  { L"reconnect",     L"断开并重新连接控制器。" },
  { L"reset",         L"重启或关闭系统。" },
  { L"rm",            L"删除文件或目录。" },
  { L"sermode",       L"查看或设置串口参数。" },
  { L"set",           L"查看或修改 Shell 环境变量。" },
  { L"setsize",       L"设置文件大小。" },
  { L"setvar",        L"设置 UEFI 变量。" },
  { L"shift",         L"移动脚本参数的位置。" },
  { L"smbiosview",    L"查看 SMBIOS 系统信息。" },
  { L"stall",         L"等待指定的微秒数。" },
  { L"time",          L"查看或设置系统时间。" },
  { L"timezone",      L"查看或设置时区。" },
  { L"touch",         L"将文件时间戳更新为当前时间。" },
  { L"type",          L"显示文件内容。" },
  { L"unload",        L"卸载驱动程序。" },
  { L"ver",           L"显示 UEFI 固件版本。" },
  { L"vol",           L"查看或修改卷信息。" }
};

/**
   function to insert string items into a list in the correct alphabetical place

   the resultant list is a double NULL terminated list of NULL terminated strings.

   upon successful return the memory must be caller freed (unless passed back in
   via a loop where it will get reallocated).

   @param[in,out] DestList    double pointer to the list. may be NULL.
   @param[in,out] DestSize    pointer to the size of list. may be 0, if DestList is NULL.
   @param[in]     Item        the item to insert.

   @retval EFI_SUCCESS        the operation was successful.
**/
EFI_STATUS
LexicalInsertIntoList (
  IN OUT   CHAR16  **DestList,
  IN OUT   UINTN   *DestSize,
  IN CONST CHAR16  *Item
  )
{
  CHAR16  *NewList;
  INTN    LexicalMatchValue;
  CHAR16  *LexicalSpot;
  UINTN   SizeOfAddedNameInBytes;

  //
  // If there are none, then just return with success
  //
  if ((Item == NULL) || (*Item == CHAR_NULL) || (StrLen (Item) == 0)) {
    return (EFI_SUCCESS);
  }

  NewList = *DestList;

  SizeOfAddedNameInBytes = StrSize (Item);
  NewList                = ReallocatePool (*DestSize, (*DestSize) + SizeOfAddedNameInBytes, NewList);
  (*DestSize)            = (*DestSize) + SizeOfAddedNameInBytes;

  //
  // Find the correct spot in the list
  //
  for (LexicalSpot = NewList
       ; LexicalSpot != NULL && LexicalSpot < NewList + (*DestSize)
       ; LexicalSpot += StrLen (LexicalSpot) + 1
       )
  {
    //
    // Get Lexical Comparison Value between PrevCommand and Command list entry
    //
    LexicalMatchValue = gUnicodeCollation->StriColl (
                                             gUnicodeCollation,
                                             (CHAR16 *)LexicalSpot,
                                             (CHAR16 *)Item
                                             );
    //
    // The new item goes before this one.
    //
    if ((LexicalMatchValue > 0) || (StrLen (LexicalSpot) == 0)) {
      if (StrLen (LexicalSpot) != 0) {
        //
        // Move this and all other items out of the way
        //
        CopyMem (
          LexicalSpot + (SizeOfAddedNameInBytes/sizeof (CHAR16)),
          LexicalSpot,
          (*DestSize) - SizeOfAddedNameInBytes - ((LexicalSpot - NewList) * sizeof (CHAR16))
          );
      }

      //
      // Stick this one in place
      //
      StrCpyS (LexicalSpot, SizeOfAddedNameInBytes/sizeof (CHAR16), Item);
      break;
    }
  }

  *DestList = NewList;
  return (EFI_SUCCESS);
}

/**
   function to add each command name from the linked list to the string list.

   the resultant list is a double NULL terminated list of NULL terminated strings.

   @param[in,out] DestList    double pointer to the list. may be NULL.
   @param[in,out] DestSize    pointer to the size of list. may be 0, if DestList is NULL.
   @param[in]     SourceList  the double linked list of commands.

   @retval EFI_SUCCESS        the operation was successful.
**/
EFI_STATUS
CopyListOfCommandNames (
  IN OUT   CHAR16        **DestList,
  IN OUT   UINTN         *DestSize,
  IN CONST COMMAND_LIST  *SourceList
  )
{
  CONST COMMAND_LIST  *Node;

  for ( Node = (COMMAND_LIST *)GetFirstNode (&SourceList->Link)
        ; SourceList != NULL && !IsListEmpty (&SourceList->Link) && !IsNull (&SourceList->Link, &Node->Link)
        ; Node = (COMMAND_LIST *)GetNextNode (&SourceList->Link, &Node->Link)
        )
  {
    LexicalInsertIntoList (DestList, DestSize, Node->CommandString);
  }

  return (EFI_SUCCESS);
}

/**
   function to add each dynamic command name to the string list.

   the resultant list is a double NULL terminated list of NULL terminated strings.

   @param[in,out] DestList    double pointer to the list. may be NULL.
   @param[in,out] DestSize    pointer to the size of list. may be 0, if DestList is NULL.

   @retval EFI_SUCCESS        the operation was successful.
   @return an error from HandleProtocol
**/
STATIC
EFI_STATUS
CopyListOfCommandNamesWithDynamic (
  IN OUT  CHAR16  **DestList,
  IN OUT  UINTN   *DestSize
  )
{
  EFI_HANDLE                          *CommandHandleList;
  CONST EFI_HANDLE                    *NextCommand;
  EFI_SHELL_DYNAMIC_COMMAND_PROTOCOL  *DynamicCommand;
  EFI_STATUS                          Status;

  CommandHandleList = GetHandleListByProtocol (&gEfiShellDynamicCommandProtocolGuid);

  //
  // If there are none, then just return with success
  //
  if (CommandHandleList == NULL) {
    return (EFI_SUCCESS);
  }

  Status = EFI_SUCCESS;

  //
  // Append those to the list.
  //
  for (NextCommand = CommandHandleList; *NextCommand != NULL && !EFI_ERROR (Status); NextCommand++) {
    Status = gBS->HandleProtocol (
                    *NextCommand,
                    &gEfiShellDynamicCommandProtocolGuid,
                    (VOID **)&DynamicCommand
                    );

    if (EFI_ERROR (Status)) {
      continue;
    }

    Status = LexicalInsertIntoList (DestList, DestSize, DynamicCommand->CommandName);
  }

  SHELL_FREE_NON_NULL (CommandHandleList);
  return (Status);
}

/**
  Attempt to print help from a dynamically added command.

  @param[in]  CommandToGetHelpOn  The unicode name of the command that help is
                                  requested on.
  @param[in]  SectionToGetHelpOn  Pointer to the section specifier(s).
  @param[in]  PrintCommandText    Print the command followed by the help content
                                  or just help.

  @retval EFI_SUCCESS             The help was displayed
  @retval EFI_NOT_FOUND           The command name could not be found
  @retval EFI_DEVICE_ERROR        The help data format was incorrect.
**/
EFI_STATUS
PrintDynamicCommandHelp (
  IN CONST CHAR16  *CommandToGetHelpOn,
  IN CONST CHAR16  *SectionToGetHelpOn,
  IN BOOLEAN       PrintCommandText
  )
{
  EFI_STATUS                          Status;
  BOOLEAN                             Found;
  EFI_HANDLE                          *CommandHandleList;
  EFI_HANDLE                          *NextCommand;
  EFI_SHELL_DYNAMIC_COMMAND_PROTOCOL  *DynamicCommand;

  Status            = EFI_NOT_FOUND;
  Found             = FALSE;
  CommandHandleList = NULL;

  CommandHandleList = GetHandleListByProtocol (&gEfiShellDynamicCommandProtocolGuid);

  if (CommandHandleList == NULL) {
    //
    // not found or out of resources
    //
    return Status;
  }

  for (NextCommand = CommandHandleList; *NextCommand != NULL; NextCommand++) {
    Status = gBS->HandleProtocol (
                    *NextCommand,
                    &gEfiShellDynamicCommandProtocolGuid,
                    (VOID **)&DynamicCommand
                    );

    if (EFI_ERROR (Status)) {
      continue;
    }

    //
    // Check execution break flag when printing multiple command help information.
    //
    if (ShellGetExecutionBreakFlag ()) {
      break;
    }

    if ((gUnicodeCollation->MetaiMatch (gUnicodeCollation, (CHAR16 *)DynamicCommand->CommandName, (CHAR16 *)CommandToGetHelpOn)) ||
        ((gEfiShellProtocol->GetAlias (CommandToGetHelpOn, NULL) != NULL) && (gUnicodeCollation->MetaiMatch (gUnicodeCollation, (CHAR16 *)DynamicCommand->CommandName, (CHAR16 *)(gEfiShellProtocol->GetAlias (CommandToGetHelpOn, NULL))))))
    {
      // Print as Shell Help if in ManPage format.
      Status = ShellPrintHelp (
                 DynamicCommand->CommandName,
                 SectionToGetHelpOn,
                 PrintCommandText
                 );
      if (Status == EFI_DEVICE_ERROR) {
        ShellPrintHiiDefaultEx (
          STRING_TOKEN (STR_HELP_INV),
          gShellLevel3HiiHandle,
          DynamicCommand->CommandName
          );
      } else if (EFI_ERROR (Status)) {
        ShellPrintHiiDefaultEx (
          STRING_TOKEN (STR_HELP_NF),
          gShellLevel3HiiHandle,
          DynamicCommand->CommandName
          );
      } else {
        Found = TRUE;
      }
    }
  }

  SHELL_FREE_NON_NULL (CommandHandleList);

  return (Found ? EFI_SUCCESS : Status);
}

/**
  Print help text matching a requested command name or pattern.

  @param[in] CommandToGetHelpOn  Command name or pattern to search.
  @param[in] SectionToGetHelpOn  Comma-separated help sections to print.
  @param[in] PrintCommandText    TRUE to print the command text heading.

  @retval SHELL_SUCCESS    Matching help text was printed.
  @retval SHELL_NOT_FOUND  No matching help text was found.
**/
STATIC
SHELL_STATUS
PrintMatchingHelp (
  CHAR16   *CommandToGetHelpOn,
  CHAR16   *SectionToGetHelpOn,
  BOOLEAN  PrintCommandText
  )
{
  EFI_STATUS    Status;
  BOOLEAN       Found;
  CONST CHAR16  *CurrentCommand;
  CHAR16        *SortedCommandList;
  UINTN         SortedCommandListSize;
  BOOLEAN       ChineseIndex;
  UINTN         Index;

  if (gUnicodeCollation->StriColl (gUnicodeCollation, CommandToGetHelpOn, L"special") == 0) {
    //
    // we need info on the special characters
    //
    ShellPrintHiiDefaultEx (STRING_TOKEN (STR_HELP_SC_HEADER), gShellLevel3HiiHandle);
    ShellPrintHiiDefaultEx (STRING_TOKEN (STR_HELP_SC_DATA), gShellLevel3HiiHandle);
    return SHELL_SUCCESS;
  }

  Found                 = FALSE;
  ChineseIndex          = (BOOLEAN)(PrintCommandText && MoeRainChinese ());
  SortedCommandList     = NULL;
  SortedCommandListSize = 0;
  CopyListOfCommandNames (&SortedCommandList, &SortedCommandListSize, ShellCommandGetCommandList (TRUE));
  CopyListOfCommandNamesWithDynamic (&SortedCommandList, &SortedCommandListSize);

  for (CurrentCommand = SortedCommandList;
       CurrentCommand != NULL && CurrentCommand < SortedCommandList + SortedCommandListSize/sizeof (CHAR16) && *CurrentCommand != CHAR_NULL;
       CurrentCommand += StrLen (CurrentCommand) + 1
       )
  {
    //
    // Checking execution break flag when print multiple command help information.
    //
    if (ShellGetExecutionBreakFlag ()) {
      break;
    }

    if ((gUnicodeCollation->MetaiMatch (gUnicodeCollation, (CHAR16 *)CurrentCommand, CommandToGetHelpOn)) ||
        ((gEfiShellProtocol->GetAlias (CommandToGetHelpOn, NULL) != NULL) && (gUnicodeCollation->MetaiMatch (gUnicodeCollation, (CHAR16 *)CurrentCommand, (CHAR16 *)(gEfiShellProtocol->GetAlias (CommandToGetHelpOn, NULL))))))
    {
      //
      // We have a command to look for help on.
      //
      if (ChineseIndex) {
        for (Index = 0; Index < ARRAY_SIZE (mChineseIndex); Index++) {
          if (StrCmp (CurrentCommand, mChineseIndex[Index].Name) == 0) {
            ShellPrintHiiDefaultEx (STRING_TOKEN (STR_HELP_COMMAND), gShellLevel3HiiHandle, CurrentCommand, mChineseIndex[Index].Summary);
            Found = TRUE;
            break;
          }
        }

        if (Index < ARRAY_SIZE (mChineseIndex)) {
          continue;
        }
      }

      Status = ShellPrintHelp (CurrentCommand, SectionToGetHelpOn, PrintCommandText);
      if (EFI_ERROR (Status)) {
        //
        // now try to match against the dynamic command list and print help
        //
        Status = PrintDynamicCommandHelp (CurrentCommand, SectionToGetHelpOn, PrintCommandText);
      }

      if (Status == EFI_DEVICE_ERROR) {
        ShellPrintHiiDefaultEx (STRING_TOKEN (STR_HELP_INV), gShellLevel3HiiHandle, CurrentCommand);
      } else if (EFI_ERROR (Status)) {
        ShellPrintHiiDefaultEx (STRING_TOKEN (STR_HELP_NF), gShellLevel3HiiHandle, CurrentCommand);
      } else {
        Found = TRUE;
      }
    }
  }

  SHELL_FREE_NON_NULL (SortedCommandList);

  if (Found) {
    return SHELL_SUCCESS;
  }

  //
  // Search the .man file for Shell applications (Shell external commands).
  //
  Status = ShellPrintHelp (CommandToGetHelpOn, SectionToGetHelpOn, FALSE);
  if (!EFI_ERROR (Status)) {
    return SHELL_SUCCESS;
  }

  if (Status == EFI_DEVICE_ERROR) {
    ShellPrintHiiDefaultEx (STRING_TOKEN (STR_HELP_INV), gShellLevel3HiiHandle, CommandToGetHelpOn);
  } else {
    ShellPrintHiiDefaultEx (STRING_TOKEN (STR_HELP_NF), gShellLevel3HiiHandle, CommandToGetHelpOn);
  }

  return SHELL_NOT_FOUND;
}

/** Main function of the 'Help' command.

  @param[in] Package    List of input parameter for the command.
**/
STATIC
SHELL_STATUS
MainCmdHelp (
  LIST_ENTRY  *Package
  )
{
  SHELL_STATUS  ShellStatus;
  CHAR16        *CommandToGetHelpOn;
  CHAR16        *SectionToGetHelpOn;
  BOOLEAN       PrintCommandText;

  PrintCommandText   = TRUE;
  CommandToGetHelpOn = NULL;
  SectionToGetHelpOn = NULL;
  ShellStatus        = SHELL_SUCCESS;

  //
  // Check for conflicting parameters.
  //
  if (ShellCommandLineGetFlag (Package, L"-usage")    &&
      ShellCommandLineGetFlag (Package, L"-section")  &&
      (ShellCommandLineGetFlag (Package, L"-verbose") || ShellCommandLineGetFlag (Package, L"-v")))
  {
    ShellPrintHiiDefaultEx (STRING_TOKEN (STR_GEN_PARAM_CON), gShellLevel3HiiHandle, L"help");
    return SHELL_INVALID_PARAMETER;
  } else if (ShellCommandLineGetRawValue (Package, 2) != NULL) {
    ShellPrintHiiDefaultEx (STRING_TOKEN (STR_GEN_TOO_MANY), gShellLevel3HiiHandle, L"help");
    return SHELL_INVALID_PARAMETER;
  }

  //
  // Get the command name we are getting help on
  //
  StrnCatGrow (&CommandToGetHelpOn, NULL, ShellCommandLineGetRawValue (Package, 1), 0);
  if ((CommandToGetHelpOn == NULL) && ShellCommandLineGetFlag (Package, L"-?")) {
    //
    // If we dont have a command and we got a simple -?
    // we are looking for help on help command.
    //
    StrnCatGrow (&CommandToGetHelpOn, NULL, L"help", 0);
  }

  if (CommandToGetHelpOn == NULL) {
    StrnCatGrow (&CommandToGetHelpOn, NULL, L"*", 0);
    StrnCatGrow (&SectionToGetHelpOn, NULL, L"NAME", 0);
  } else {
    PrintCommandText = FALSE;
    //
    // Get the section name for the given command name
    //
    if (ShellCommandLineGetFlag (Package, L"-section")) {
      StrnCatGrow (&SectionToGetHelpOn, NULL, ShellCommandLineGetValue (Package, L"-section"), 0);
    } else if (ShellCommandLineGetFlag (Package, L"-usage")) {
      StrnCatGrow (&SectionToGetHelpOn, NULL, L"NAME,SYNOPSIS", 0);
    } else if (ShellCommandLineGetFlag (Package, L"-verbose") || ShellCommandLineGetFlag (Package, L"-v")) {
    } else {
      //
      // The output of help <command> will display NAME, SYNOPSIS, OPTIONS, DESCRIPTION, and EXAMPLES sections.
      //
      StrnCatGrow (&SectionToGetHelpOn, NULL, L"NAME,SYNOPSIS,OPTIONS,DESCRIPTION,EXAMPLES", 0);
    }
  }

  ShellStatus = PrintMatchingHelp (CommandToGetHelpOn, SectionToGetHelpOn, PrintCommandText);
  if ((CommandToGetHelpOn != NULL) && (StrCmp (CommandToGetHelpOn, L"*") == 0)) {
    //
    // If '*' then the command entered was 'Help' without qualifiers, This footer
    // provides additional info on help switches
    //
    ShellPrintHiiDefaultEx (STRING_TOKEN (STR_HELP_FOOTER), gShellLevel3HiiHandle);
  }

  if (CommandToGetHelpOn != NULL) {
    FreePool (CommandToGetHelpOn);
  }

  if (SectionToGetHelpOn != NULL) {
    FreePool (SectionToGetHelpOn);
  }

  return ShellStatus;
}

STATIC CONST SHELL_PARAM_ITEM  ParamList[] = {
  { L"-usage",   TypeFlag     },
  { L"-section", TypeMaxValue },
  { L"-verbose", TypeFlag     },
  { L"-v",       TypeFlag     },
  { NULL,        TypeMax      }
};

/**
  Function for 'help' command.

  @param[in] ImageHandle  Handle to the Image (NULL if Internal).
  @param[in] SystemTable  Pointer to the System Table (NULL if Internal).
**/
SHELL_STATUS
EFIAPI
ShellCommandRunHelp (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS    Status;
  LIST_ENTRY    *Package;
  CHAR16        *ProblemParam;
  SHELL_STATUS  ShellStatus;

  ProblemParam = NULL;
  ShellStatus  = SHELL_SUCCESS;

  //
  // initialize the shell lib (we must be in non-auto-init...)
  //
  Status = ShellInitialize ();
  ASSERT_EFI_ERROR (Status);

  Status = CommandInit ();
  ASSERT_EFI_ERROR (Status);

  //
  // parse the command line
  //
  Status = ShellCommandLineParse (ParamList, &Package, &ProblemParam, TRUE);
  if (EFI_ERROR (Status)) {
    if ((Status == EFI_VOLUME_CORRUPTED) && (ProblemParam != NULL)) {
      ShellPrintHiiDefaultEx (STRING_TOKEN (STR_GEN_PROBLEM), gShellLevel3HiiHandle, L"help", ProblemParam);
      FreePool (ProblemParam);
      ShellStatus = SHELL_INVALID_PARAMETER;
    } else {
      ASSERT (FALSE);
    }

    return ShellStatus;
  }

  ShellStatus = MainCmdHelp (Package);

  //
  // free the command line package
  //
  ShellCommandLineFreeVarList (Package);

  return (ShellStatus);
}
