#!/usr/bin/env python3
"""Generate the wide (16x19) glyph table used by GraphicsConsoleDxe.

The glyph bitmaps come from the GNU Unifont .hex distribution
(https://unifoundry.com/unifont/), which is licensed under the GNU GPL v2+
with the Unifont embedding exception.  The generated file embeds only the
bitmaps used by the MoeRain firmware UI plus a set of common characters.

Usage:
  python GenWideFont.py [path-to-unifont.hex]

If no path is given, Unifont.hex is taken from UNIFONT_HEX or from
../unifont.hex relative to this script.
"""

import os
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, "..", ".."))
OUTPUT = os.path.join(
    REPO_ROOT,
    "MdeModulePkg", "Universal", "Console", "GraphicsConsoleDxe",
    "MoeRainWideFont.c",
)

# Files whose UTF-8 text must be fully covered by the generated table.
TEXT_FILES = [
    "MoeRainPkg/BootSplashDxe/MoeRainBootSplash.c",
    "MoeRainPkg/BootSplashDxe/MoeRainHardware.c",
    "MdeModulePkg/Application/UiApp/FrontPageStrings.uni",
    "MdeModulePkg/Library/DeviceManagerUiLib/DeviceManagerStrings.uni",
    "MdeModulePkg/Library/BootManagerUiLib/BootManagerStrings.uni",
    "MdeModulePkg/Library/BootMaintenanceManagerUiLib/BootMaintenanceManagerStrings.uni",
    "MdeModulePkg/Library/FileExplorerLib/FileExplorerString.uni",
    "MdeModulePkg/Application/BootManagerMenuApp/BootManagerMenuStrings.uni",
    "MdeModulePkg/Library/CustomizedDisplayLib/CustomizedDisplayLib.uni",
    "MdeModulePkg/Universal/DisplayEngineDxe/FormDisplayStr.uni",
    "MdeModulePkg/Universal/DriverHealthManagerDxe/DriverHealthManagerStrings.uni",
    "MdeModulePkg/Universal/Disk/RamDiskDxe/RamDiskHiiStrings.uni",
    "OvmfPkg/PlatformDxe/Platform.uni",
    "ShellPkg/Application/Shell/Shell.uni",
    "ShellPkg/Library/UefiShellLevel1CommandsLib/UefiShellLevel1CommandsLib.uni",
    "ShellPkg/Library/UefiShellLevel2CommandsLib/UefiShellLevel2CommandsLib.uni",
    "ShellPkg/Library/UefiShellLevel3CommandsLib/UefiShellLevel3CommandsLib.uni",
    "ShellPkg/Library/UefiShellLevel3CommandsLib/Help.c",
    "MdeModulePkg/Universal/DisplayEngineDxe/FormDisplay.c",
    "MdeModulePkg/Library/CustomizedDisplayLib/CustomizedDisplayLib.c",
    "MoeRainPkg/UstcIPxe/UstcIPxe.c",
    "MdeModulePkg/Include/Library/MoeRainBootLabel.h",
]

# DUET's first-stage volume has a fixed upper bound below the page tables.
# Only the PVE build contains the network and TPM setup forms.
PVE_FILES = [
    "NetworkPkg/Ip4Dxe/Ip4Config2Nv.c",
    "NetworkPkg/Ip6Dxe/Ip6ConfigNv.c",
    "NetworkPkg/IScsiDxe/IScsiConfig.c",
    "NetworkPkg/HttpBootDxe/HttpBootConfig.c",
    "NetworkPkg/VlanConfigDxe/VlanConfigImpl.c",
    "SecurityPkg/Tcg/Tcg2Config/Tcg2ConfigStrings.uni",
    "NetworkPkg/HttpBootDxe/HttpBootConfigStrings.uni",
    "NetworkPkg/Ip4Dxe/Ip4DxeStrings.uni",
    "NetworkPkg/Ip6Dxe/Ip6DxeStrings.uni",
    "NetworkPkg/IScsiDxe/IScsiConfigStrings.uni",
    "NetworkPkg/TlsAuthConfigDxe/TlsAuthConfigDxeStrings.uni",
    "NetworkPkg/VlanConfigDxe/VlanConfigStrings.uni",
]

# Full-width / CJK punctuation used by the UI even when a file does not
# happen to contain it yet.
EXTRA_CHARS = (
    "，。、：；！？（）《》〈〉【】「」『』…—·"
    "　"
    # Messages printed from string literals written with \u escapes.
    "未找到可启动的选项或设备按任意键进入启动管理器菜单"
)

# Common simplified characters, so short strings typed or added later (boot
# option descriptions, OEM strings, ...) still render.
COMMON_CHARS = (
    "的一是了我不人在他有这个上们来到时大地为子中你说生国年着就那和要她出也得里后自以"
    "会家可下而过天去能对小多然于心学么之都好看起发当没成只如事把还用第样道想作种开"
    "美总从无情己面最女但现前些所同日手又行意动方期它头经长儿回位分爱老因很给名法间"
    "知世什两次使身者被高已亲其进此话常与活正感见明问力理点文几定本公特做外孩相西果"
    "走将月十实向声车全信重三机工物气每并别真打太新比才便夫再书部水像眼等体却加电主"
    "界门利海受听表德少代员许先口由死安写性马光白或住难望教命花结乐色更拉东神记处让"
    "母父应直字场平报友关放至张认接告入笑内英军候民岁往何度山觉路带万男边风解叫任金"
    "快原吃妈变通师立象数四失满战远格士音轻目条呢病始达深完今提求清王化空业思切怎非"
    "找片钱吗语元喜曾离飞科言干流欢约各即指合反题必该论交终林请医晚制球决传画保读运"
    "及则房早院量苦火布品近坐产答星精视五连司巴奇管类未朋且婚台夜青北队久乎越观落尽"
    "形影红爸百令周吧识步希术留市半热送兴造谈容极随演收首根讲整式取照办强石古华拿计"
    "您装似足双妻转诉米称丽客南领节衣站黑刻统断福城故历惊脸选包紧争另建维绝树系伤示"
    "愿持千史谁准联妇纪基买志静阿诗独复痛消社算义竟确酒需单治卡幸兰念举仅钟怕共毛句"
    "息功官待究跟穿室易游程号居考突皮哪费倒价图具刚脑永歌响商礼细专黄块脚味灵改据般"
    "破引食仍存众注笔甚某沉血备习校默务土微娘须试怀料调广苏显赛查密议底列富梦错座参"
    "八除跑亮假印设线温虽掉京初养香停际致阳纸李纳验助激够严证帝饭忘趣支春集丈木研班"
    "普导顿睡展跳获艺六波察群皇段急庭创区奥器谢弟店否害草排背止组州朝封睛板角况曲馆"
    "育忙质河续哥呼若推境遇雨标姐充围案伦护冷警贝著雪索剧啊船险烟依斗值帮汉慢佛肯闻"
    "唱沙局伯族低玩资屋击速顾泪洲团圣旁堂兵七露园牛哭旅街劳型烈姑陈莫鱼异抱宝权鲁简"
    "态级票怪寻杀律胜份汽右洋范床舞秘午登楼贵吸责例追较职属渐左录丝牙党继托赶章智冲"
    "叶胡吉卖坚喝肉遗救修松临藏担戏善卫药悲敢靠伊村戴词森耳差短祖云规窗散迷油旧适乡"
    "架恩投弹铁博雷府压超负勒杂醒洗采毫嘴毕九冰既状乱景席珍童顶派素脱农疑练野按犯拍"
    "征坏骨余承置"
)

# Hanzi that are already covered by the narrow glyph table.
NARROW_RANGES = ((0x2550, 0x256C),)
NARROW_ASCII_MAX = 0x7E


def load_unifont(path):
    glyphs = {}
    with open(path, "r", encoding="utf-8") as hex_file:
        for line in hex_file:
            line = line.strip()
            if not line:
                continue
            codepoint, bitmap = line.split(":", 1)
            glyphs[int(codepoint, 16)] = bitmap
    return glyphs


def used_chars(paths):
    chars = set()
    for relative in paths:
        path = os.path.join(REPO_ROOT, relative)
        with open(path, "r", encoding="utf-8-sig") as text_file:
            for char in text_file.read():
                if ord(char) > NARROW_ASCII_MAX:
                    chars.add(char)
    return chars


def is_narrow_char(char):
    codepoint = ord(char)
    if codepoint < 0x2E80:
        return True
    return any(start <= codepoint <= end for start, end in NARROW_RANGES)


def glyph_bytes(bitmap, char):
    """Return (column1, column2) bytes for a 16x19 cell.

    Unifont stores 16-wide glyphs as two hex bytes per row (MSB leftmost).
    The 16 rows are placed at cell rows 2..17 so the ideographs sit on the
    same baseline as the 8x19 latin glyphs.
    """
    if len(bitmap) != 64:
        raise ValueError(
            "U+%04X (%s) is not a 16-pixel-wide Unifont glyph" % (ord(char), char)
        )

    rows = [bitmap[index:index + 4] for index in range(0, 64, 4)]
    column1 = [0x00, 0x00]
    column2 = [0x00, 0x00]

    for row in rows:
        column1.append(int(row[0:2], 16))
        column2.append(int(row[2:4], 16))

    while len(column1) < 19:
        column1.append(0x00)
        column2.append(0x00)

    return column1, column2


def format_array(values):
    return ", ".join("0x%02X" % value for value in values)


def main():
    if len(sys.argv) > 1:
        hex_path = sys.argv[1]
    elif os.environ.get("UNIFONT_HEX"):
        hex_path = os.environ["UNIFONT_HEX"]
    else:
        hex_path = os.path.join(SCRIPT_DIR, "unifont.hex")

    unifont = load_unifont(hex_path)

    required = set(EXTRA_CHARS) | used_chars(TEXT_FILES)
    # Keep all UI glyphs in EFILDR16, but limit its optional, frequency-ordered
    # vocabulary to leave room below DUET's fixed page tables.
    optional = set(COMMON_CHARS)
    excluded = (used_chars(PVE_FILES) | (optional - set(COMMON_CHARS[:480]))) - required
    chars = sorted(ch for ch in required | optional | excluded if not is_narrow_char(ch))

    missing = [ch for ch in chars if ord(ch) not in unifont]
    if missing:
        raise SystemExit(
            "Unifont is missing: %s"
            % ", ".join("U+%04X %s" % (ord(ch), ch) for ch in missing)
        )

    lines = [
        "/** @file",
        "  Wide (16x19) glyph table for the MoeRain firmware UI.",
        "",
        "  Generated by MoeRainPkg/Tools/GenWideFont.py from GNU Unifont",
        "  (unifont-17.0.01.hex).  Unifont is distributed under the GNU GPL",
        "  version 2 or later with the Unifont embedding exception; only the",
        "  glyph bitmaps below are embedded in this firmware.",
        "",
        "  SPDX-License-Identifier: GPL-2.0-or-later",
        "**/",
        "",
        '#include "GraphicsConsole.h"',
        "",
        "EFI_WIDE_GLYPH  gMoeRainWideGlyphData[] = {",
    ]

    guarded = False
    for char in chars:
        if (char in excluded) != guarded:
            guarded = not guarded
            lines.append("#ifndef MOERAIN_DUET" if guarded else "#endif")
        column1, column2 = glyph_bytes(unifont[ord(char)], char)
        lines.append(
            "  { 0x%04X, 0x00, { %s }, { %s }, { 0x00, 0x00, 0x00 } },"
            % (ord(char), format_array(column1), format_array(column2))
        )

    if guarded:
        lines.append("#endif")
    lines.append("};")
    lines.append("")
    lines.append(
        "// Size of the wide glyph table, in bytes."
    )
    lines.append("UINT32  mMoeRainWideFontSize = sizeof (gMoeRainWideGlyphData);")
    lines.append("")

    with open(OUTPUT, "w", encoding="utf-8", newline="\r\n") as out_file:
        out_file.write("\n".join(lines))

    print("Wrote %s (%d glyphs)" % (OUTPUT, len(chars)))


if __name__ == "__main__":
    main()
