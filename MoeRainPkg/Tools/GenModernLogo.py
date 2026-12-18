"""Encode the MoeRain P6 artwork as a lossless, cropped GOP palette image."""
# SPDX-License-Identifier: BSD-2-Clause-Patent
from pathlib import Path
import re
import sys


def thinkpad_canvas(data):
    # The supplied 1195x444 image has unequal black borders. Center the ink,
    # averaging 2x2 blocks and limiting shades to fit DUET's low-memory loader.
    header = re.match(rb'P6\s+1195\s+444\s+255(?:\r\n|\s)', data)
    if not header or len(data) - header.end() != 1195 * 444 * 3:
        raise SystemExit('Expected Assets/ThinkPad.ppm (1195x444 P6 RGB)')
    source = data[header.end():]
    canvas = bytearray(1280 * 720 * 3)
    stride = 1195 * 3
    for y in range(191):
        for x in range(552):
            pos = (32 + 2 * y) * stride + (38 + 2 * x) * 3
            dest = ((264 + y) * 1280 + 364 + x) * 3
            for channel in range(3):
                i = pos + channel
                total = source[i] + source[i+3] + source[i+stride] + source[i+stride+3]
                canvas[dest + channel] = ((total + 34) // 68) * 17
    return b'P6\n1280 720\n255\n' + canvas


def generate(source, thinkpad=False):
    data = source.read_bytes()
    if thinkpad:
        data = thinkpad_canvas(data)
    header = re.match(rb'P6\s+1280\s+720\s+255(?:\r\n|\s)', data)
    if not header or len(data) - header.end() != 1280 * 720 * 3:
        raise SystemExit('Expected a 1280x720 binary PPM (P6, 8-bit RGB)')

    # Trim black margins symmetrically so the original placement is preserved.
    palette = {b'\0\0\0': 0}
    indices = bytearray()
    left, top = 640, 360
    for pos in range(header.end(), len(data), 3):
        rgb = data[pos:pos + 3]
        index = palette.setdefault(rgb, len(palette))
        if index > 255:
            raise SystemExit('Modern splash artwork must use at most 256 colors')
        if index:
            y, x = divmod(len(indices), 1280)
            left = min(left, x, 1279 - x)
            top = min(top, y, 719 - y)
        indices.append(index)
    if len(palette) == 1:
        raise SystemExit('Empty splash artwork')

    lines = [f'// Generated from Assets/{source.name} by GenModernLogo.py',
             'STATIC CONST EFI_GRAPHICS_OUTPUT_BLT_PIXEL mLogoColors[] = {']
    for red, green, blue in palette:
        lines.append(f'  {{ {blue}, {green}, {red}, 0 }},')
    lines.extend(['};', f'STATIC CONST UINT8 mLogoPixels[][{1280 - 2 * left}] = {{'])
    for row in range(top, 720 - top):
        pixels = indices[row * 1280 + left:(row + 1) * 1280 - left]
        lines.append('  {' + ','.join(map(str, pixels)) + '},')
    return ('\n'.join(lines) + '\n};\n').encode('ascii')


if __name__ == '__main__':
    root = Path(__file__).resolve().parents[2]
    thinkpad = sys.argv[1:] == ['thinkpad']
    if sys.argv[1:] and not thinkpad:
        raise SystemExit('Usage: GenModernLogo.py [thinkpad]')
    output = root / 'Build' / ('MoeRainThinkPad' if thinkpad else 'MoeRainModern') / 'ModernLogo.h'
    content = generate(root / 'Assets' / ('ThinkPad.ppm' if thinkpad else 'Firmware Logo.ppm'), thinkpad)
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_bytes() != content:
        output.write_bytes(content)
