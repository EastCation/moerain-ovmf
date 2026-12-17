"""Encode the MoeRain P6 artwork as a lossless, cropped GOP palette image."""
# SPDX-License-Identifier: BSD-2-Clause-Patent
from pathlib import Path
import re


def generate(source):
    data = source.read_bytes()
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

    lines = ['// Generated from Assets/Firmware Logo.ppm by GenModernLogo.py',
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
    output = root / 'Build/MoeRainModern/ModernLogo.h'
    content = generate(root / 'Assets/Firmware Logo.ppm')
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_bytes() != content:
        output.write_bytes(content)
