"""Package the project's glass and spray atlases for Source's DXT5 texture loader."""
from __future__ import annotations

import argparse
import io
import lzma
import struct
from pathlib import Path

PACKAGES = Path(__file__).resolve().parents[2] / 'packages'
GLASS = ('crack', 'crush', 'edge', 'wire', 'craze', 'crumb', 'pile', 'frost')
WATER = ('spray', 'air', 'wet')


def vtf(width: int, height: int, levels: list[bytes]) -> bytes:
    """VTF 7.2, DXT5, NOLOD and EIGHTBITALPHA. VTF stores the smallest level first."""
    if width & (width - 1) or height & (height - 1) or not 1 <= max(width, height) <= 4096:
        raise ValueError('unexpected atlas dimensions')
    if not min(width, height) or len(levels) != max(width, height).bit_length():
        raise ValueError('incomplete mip chain')
    for i, level in enumerate(levels):
        blocks = max(1, width >> (i + 2)) * max(1, height >> (i + 2))
        if len(level) != blocks * 16:
            raise ValueError(f'wrong DXT5 byte count at mip {i}')
    header = b'VTF\0' + struct.pack('<IIIHHIHH4x3f4xfiBiBBH', 7, 2, 80, width, height, 0x2200, 1, 0,
                                   .5, .5, .5, 1., 15, len(levels), -1, 0, 0, 1)
    return header.ljust(80, b'\0') + b''.join(reversed(levels))


def atlas(path: Path) -> bytes:
    # VTF cannot use the BC7 glass pictures directly. Convert each at its
    # original UV boundaries. The three-column pile also needs a power-of-two width.
    from PIL import Image

    with Image.open(io.BytesIO(lzma.decompress(path.read_bytes()))) as dds:
        if dds.format != 'DDS' or dds.mode != 'RGBA':
            raise ValueError(f'{path.name} is not an RGBA DDS')
        image = dds.copy()
    if image.size == (3072, 1024):
        image = image.resize((2048, 1024), Image.Resampling.BOX)
    width, height = image.size
    levels = []
    while True:
        buffer = io.BytesIO()
        image.save(buffer, format='DDS', pixel_format='DXT5')
        data = buffer.getvalue()
        if data[84:88] != b'DXT5':
            raise ValueError('a Pillow version with DXT5 output is required')
        levels.append(data[128:])
        if image.size == (1, 1):
            return vtf(width, height, levels)
        image = image.resize(tuple(max(1, n // 2) for n in image.size), Image.Resampling.BOX)


def build(out: Path) -> None:
    for names, folder, suffix, destination in (
        (GLASS, 'glass/mods/nlglass_rtx/textures', '.a.rtex.dds.xz', 'glass/materials/nlglass/source'),
        (WATER, 'fixes/garrysmod/rtx-remix/mods/rtx_water/textures', '_a.dds.xz',
         'fixes/garrysmod/garrysmod/addons/rtx_water/materials/rtx_water/source'),
    ):
        target = out / destination
        target.mkdir(parents=True, exist_ok=True)
        for name in names:
            (target / (name + '.vtf')).write_bytes(atlas(PACKAGES / folder / (name + suffix)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True, type=Path)
    build(parser.parse_args().out)
