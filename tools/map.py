"""Makes the map's pictures, assets/textures/map_*.png: the front, the back and
the copper, each at three sizes, one byte a pixel, packed.

    python tools/map.py [top] [bottom] [copper]

A picture is stored in the alpha of a PNG, 2048 bytes a row, as MapPicture
reads it:

    'DMAP', how many levels
    for each level: width, height, first block, blocks
    how many blocks
    for each block: offset, packed size, size
    the palette, 192 colours
    the blocks, packed with LZ4

The front and the back are colours of the palette. The copper's byte is
front (0-3) + 4 * back (0-3) + 16 * ground (0-2) + 48 * power (0-2). Ground and
power say how much of the pixel is copper. Front and back are 1 for the areas
filled with ground, which are most of the board, and up to 3 for the tracks and
pads on them, by how much of the pixel these cover.
"""
import struct
import sys

import lz4.block
import numpy as np
from PIL import Image, ImageFilter

from board import OUT, PROJECT, Board

# Pixels a millimetre of each level, and the board in millimetres.
LEVELS = (9, 15, 25)
WIDTH, HEIGHT = 90, 60
# Space round the board in the map, and in the render.
EDGE, MARGIN = 2, 6

COLORS = 192
BACKGROUND, SHADOW = (13, 20, 36), (3, 5, 11)
OUTSIDE, HOLE = 144, 145

ROW, BLOCK = 2048, 256 * 1024

Image.MAX_IMAGE_PIXELS = None


def pack(levels, palette):
    """The levels as one run of bytes."""
    # The engine reads rows of a multiple of 64.
    levels = [np.pad(a, ((0, 0), (0, -a.shape[1] % 64)), mode='edge') for a in levels]
    sizes, blocks = b'', []
    for level in levels:
        data = level.tobytes()
        mine = [data[i:i + BLOCK] for i in range(0, len(data), BLOCK)]
        sizes += struct.pack('<4I', level.shape[1], level.shape[0], len(blocks), len(mine))
        blocks += mine
    packed = [lz4.block.compress(b, mode='high_compression', compression=12, store_size=False) for b in blocks]
    at = 8 + len(sizes) + 4 + 12 * len(blocks) + 4 * COLORS
    table = b''
    for block, small in zip(blocks, packed):
        table += struct.pack('<3I', at, len(small), len(block))
        at += len(small)
    return b''.join([b'DMAP', struct.pack('<I', len(levels)), sizes, struct.pack('<I', len(blocks)), table,
                     struct.pack(f'<{COLORS}I', *palette), *packed])


def save(name, levels, palette):
    data = pack(levels, palette)
    rows = -(-len(data) // ROW)
    alpha = Image.frombytes('L', (ROW, rows), data.ljust(rows * ROW, b'\0'))
    path = PROJECT / f'assets/textures/{name}.png'
    Image.merge('LA', (Image.new('L', alpha.size, 0), alpha)).save(path, compress_level=1)
    print(f'{name}: {len(data) / 1e6:.2f} MB')


def photo(side):
    """The render on the map's background, with a soft shadow, at each level."""
    image = Image.open(OUT / f'render_{side}.png')
    if side == 'bottom':
        image = image.rotate(180)
    scale = image.width / (WIDTH + 2 * MARGIN)
    if scale < LEVELS[-1] * 1.5:
        sys.exit('The render is too small for the map.')
    cut = round((MARGIN - EDGE) * scale)
    image = image.crop((cut, cut, image.width - cut, image.height - cut))

    alpha = image.getchannel('A')
    shadow = Image.new('L', image.size, 0)
    shadow.paste(alpha, (0, round(.35 * scale)))
    shadow = shadow.resize((image.width // 8, image.height // 8), Image.Resampling.BOX)
    shadow = shadow.filter(ImageFilter.GaussianBlur(.55 * scale / 8)).resize(image.size, Image.Resampling.BICUBIC)
    whole = Image.new('RGB', image.size, BACKGROUND)
    whole.paste(SHADOW, mask=shadow.point(lambda v: int(v * .8)))
    whole.paste(image.convert('RGB'), mask=alpha)
    return [whole.resize(((WIDTH + 2 * EDGE) * n, (HEIGHT + 2 * EDGE) * n), Image.Resampling.LANCZOS)
            .filter(ImageFilter.UnsharpMask(.6, 60, 0)) for n in LEVELS]


def quantized(images):
    """The pictures in colours of one palette, whose first is the background."""
    random = np.random.default_rng(1)
    count = 1 << 18
    # As much of the small sizes as of the large one.
    sample = np.concatenate([np.asarray(i).reshape(-1, 3)[random.integers(0, i.width * i.height, count)]
                             for i in images])
    found = Image.fromarray(sample.reshape(-1, 1024, 3)).quantize(
        COLORS - 1, method=Image.Quantize.MAXCOVERAGE, kmeans=3)
    colors = np.array(found.getpalette()[:3 * (COLORS - 1)], np.uint8).reshape(-1, 3)
    palette = np.concatenate([[BACKGROUND], colors]).astype(np.uint8)
    holder = Image.new('P', (1, 1))
    holder.putpalette(palette.tobytes().ljust(768, b'\0'))
    out = []
    for image in images:
        pixels = np.asarray(image.quantize(palette=holder, dither=Image.Dither.NONE)).copy()
        pixels[pixels >= COLORS] = 0
        pixels[(np.asarray(image) == BACKGROUND).all(axis=2)] = 0
        out.append(pixels)
    return out, palette


def copper():
    """What copper each pixel has, on all four layers."""
    board = Board()
    holes = np.asarray(board.holes(vias=True))
    masks = {name: np.asarray(board.copper(layer, zones)) for name, layer, zones in (
        ('front', 'F.Cu', True), ('ground', 'In2.Cu', True), ('power', 'In1.Cu', True), ('back', 'B.Cu', True),
        ('front lines', 'F.Cu', False), ('back lines', 'B.Cu', False))}
    masks = {name: np.where(holes > 127, 0, mask) for name, mask in masks.items()}
    masks['holes'] = holes

    out = []
    for n in LEVELS:
        size = WIDTH * n, HEIGHT * n
        # The board's right side is the map's upper one.
        share = {name: np.asarray(Image.fromarray(np.rot90(mask).astype(np.uint8)).resize(
            size, Image.Resampling.BOX)).astype(float) / 255 for name, mask in masks.items()}

        def steps(name, count):
            return np.rint(share[name] * (count - 1)).astype(np.uint8)

        def outer(name):
            return np.maximum(steps(name + ' lines', 4), share[name] > .5)

        pixels = outer('front') + 4 * outer('back') + 16 * steps('ground', 3) + 48 * steps('power', 3)
        pixels[share['holes'] > .6] = HOLE
        out.append(np.pad(pixels, EDGE * n, constant_values=OUTSIDE).astype(np.uint8))
    return out


def main():
    for name in sys.argv[1:] or ['top', 'bottom', 'copper']:
        if name == 'copper':
            save('map_copper', copper(), [0] * COLORS)
            continue
        levels, palette = quantized(photo(name))
        save(f'map_{name}', levels, [int(r) | int(g) << 8 | int(b) << 16 for r, g, b in palette])
        for pixels, n in zip(levels, LEVELS):
            Image.fromarray(palette[pixels]).save(OUT / f'map_{name}_{n}.png')


if __name__ == '__main__':
    main()
