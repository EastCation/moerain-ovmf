"""Build a disposable BIOS/IDE test image from a MoeRain X64 RELEASE build."""
import lzma
import sys
from zlib import crc32
from pathlib import Path
from struct import pack, pack_into, unpack_from

pkg = Path(__file__).resolve().parent
boot = pkg / 'BootSector/bin'
build = (Path(sys.argv[1]) if __name__ == '__main__' and len(sys.argv) > 1
         else pkg.parent / 'Build/DuetPkgX64/RELEASE_VS2026')
fv = build / 'FV'
pages = 0x70000


def compress(data):
    # The UEFI decoder expects the actual size, not the streaming sentinel.
    # Four literal context bits improve compression of the DXE volume while
    # keeping the decoder's probability table within its 64 KiB workspace.
    options = dict(id=lzma.FILTER_LZMA1, preset=9 | lzma.PRESET_EXTREME, pb=0, lc=4)
    blob = lzma.compress(data, format=lzma.FORMAT_ALONE, filters=[options])
    return blob[:5] + pack('<Q', len(data)) + blob[13:]


def loader():
    files = [build / 'X64/EfiLoader.efi', build / 'X64/DxeIpl.efi',
             build / 'X64/DxeCore.efi', fv / 'DUETEFIMAINFV.Fv']
    offset = 16 + 64 * len(files)
    directory = bytearray()
    payload = bytearray()
    for index, path in enumerate(files):
        data = path.read_bytes()
        if index:
            data = compress(data)
        else:
            pe = unpack_from('<I', data, 0x3c)[0]
            base = unpack_from('<Q', data, pe + 48)[0]
            size = unpack_from('<I', data, pe + 80)[0]
            if base != 0x200000 or base + size > 0x400000:
                raise ValueError('Unexpected X64 EfiLoader memory layout')
        directory += pack('<III52s', 0, offset, len(data), path.name.encode())
        payload += data
        offset += len(data)
    image = bytearray((boot / 'St16_64.com').read_bytes())
    image += (boot / 'efi64.com2').read_bytes()
    image += pack('<4sIII', b'EFIL', 0, offset, len(files)) + directory + payload
    print('Bytes available before page tables:', pages - len(image))
    if len(image) > pages:
        raise ValueError('EFILDR overlaps the page tables at physical 0x90000')
    # Identity map 4 GiB via 2 MiB pages, starting at 0x20000 + pages.
    image.extend(bytes(pages + 0x6000 - len(image)))
    pack_into('<Q', image, pages, 0x91003)
    for i in range(4):
        pack_into('<Q', image, pages + 4096 + i * 8, 0x92003 + i * 4096)
    for i in range(2048):
        pack_into('<Q', image, pages + 8192 + i * 8, 0x83 + i * 0x200000)
    return image


def disk_image(loader_data, extras):
    # Single active 32 MiB FAT16 partition, 4 KiB clusters, two FATs.
    start = 2048
    sectors = 65536
    disk = bytearray((start + sectors) * 512)
    disk[:512] = (boot / 'Mbr.com').read_bytes()
    pack_into('<B3sB3sII', disk, 446, 0x80, b'\x00\x21\x02', 6,
              b'\x00\x30\x43', start, sectors)
    base = start * 512
    disk[base:base + 512] = (boot / 'bs16.com').read_bytes()
    pack_into('<HBHBHHBHHHIIBBBI', disk, base + 11, 512, 8, 1, 2, 512, 0,
              0xf8, 32, 63, 16, start, sectors, 0x80, 0, 0x29, 0x4d4f4552)
    chain = [0xfff8, 0xffff]
    files = [(b'EFILDR16   ', loader_data), (b'MOERAIN FV ', extras)]
    for index, (name, data) in enumerate(files):
        first = len(chain)
        count = (len(data) + 4095) // 4096
        chain.extend(range(first + 1, first + count))
        chain.append(0xffff)
        pack_into('<11sB14xHI', disk, base + 65 * 512 + 32 * index, name, 32, first, len(data))
        pos = base + 97 * 512 + (first - 2) * 4096
        disk[pos:pos + len(data)] = data
    for sector in (1, 33):
        pack_into(f'<{len(chain)}H', disk, base + sector * 512, *chain)
    return disk


if __name__ == '__main__':
    data = loader()
    extras = (fv / 'DUETEXTRAS.Fv').read_bytes()
    if len(extras) != 3 * 1024 * 1024:
        raise ValueError('Unexpected DUET extension volume size')
    extras += pack('<I', crc32(extras))
    (fv / 'MOERAIN.FV').write_bytes(extras)
    (fv / 'EFILDR16').write_bytes(data)
    (fv / 'MoeRain-Duet.img').write_bytes(disk_image(data, extras))
