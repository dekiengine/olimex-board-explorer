"""Draws the mouse pointer: a slim arrow, its tip at pixel (2, 2)."""
from pathlib import Path

from PIL import Image, ImageDraw

TARGET = Path(__file__).resolve().parent.parent / 'assets/textures/pointer.png'
WIDTH, HEIGHT = 20, 26
# Drawn this many times larger, then made small.
FINER = 16
# The tip, the left foot, the notch, the right foot.
SHAPE = [(2.5, 2.5), (2.5, 20.5), (7.3, 16.0), (15.0, 15.2)]


def arrow(grow):
    """The arrow's mask, with round corners, grown by some pixels."""
    mask = Image.new('L', (WIDTH * FINER, HEIGHT * FINER), 0)
    draw = ImageDraw.Draw(mask)
    points = [(x * FINER, y * FINER) for x, y in SHAPE]
    draw.polygon(points, fill=255)
    r = grow * FINER
    for start, end in zip(points, points[1:] + points[:1]):
        draw.line([start, end], fill=255, width=int(2 * r))
        draw.ellipse([start[0] - r, start[1] - r, start[0] + r, start[1] + r], fill=255)
    return mask.resize((WIDTH, HEIGHT), Image.Resampling.BOX)


def main():
    pointer = Image.new('RGBA', (WIDTH, HEIGHT), (14, 22, 40, 0))
    pointer.putalpha(arrow(1.5))
    white = Image.new('RGBA', (WIDTH, HEIGHT), (255, 255, 255, 255))
    white.putalpha(arrow(.5))
    pointer.alpha_composite(white)
    pointer.save(TARGET)


if __name__ == '__main__':
    main()
