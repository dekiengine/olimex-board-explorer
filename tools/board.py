"""Reads the board from Olimex's design files: the KiCad file and the Gerbers.

Everything is in millimetres from the board's corner, x right and y down, as
KiCad has it. Run as a program it writes what the other tools need into
generated/board: board.json (parts and pads) and the pictures of the bare
board, top.png and bottom.png.
"""
import json
import math
import os
import re
from dataclasses import dataclass, field
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

PROJECT = Path(__file__).resolve().parent.parent
# Where https://github.com/OLIMEX/ESP32-P4-PC is cloned to.
OLIMEX = Path(os.environ.get('OLIMEX', PROJECT / 'generated/olimex'))
DESIGN = OLIMEX / 'HARDWARE/ESP32-P4-PC-Rev.D'
NAME = 'ESP32-P4-PC_Rev_D'
OUT = PROJECT / 'generated/board'

# Pixels a millimetre in the pictures made here.
SCALE = 48

MASK, MASK_ON_COPPER = (112, 10, 16), (158, 20, 26)
LAMINATE, GOLD, INK, HOLE = (150, 130, 90), (228, 184, 92), (236, 232, 226), (10, 8, 8)


@dataclass
class Pad:
    part: int
    pin: str
    net: int
    layers: list
    outlines: list
    # The openings in the solder mask, a little larger than the pad.
    openings: list
    plated: bool
    drill: list | None = None

    def on(self, layer):
        return any(name == layer or (name.startswith('*.') and layer.endswith(name[1:]))
                   or (name == 'F&B.Cu' and layer in ('F.Cu', 'B.Cu')) for name in self.layers)


@dataclass
class Part:
    ref: str
    value: str
    back: bool
    # The name of its shape: what kind of housing it has.
    shape: str
    nets: list = field(default_factory=list)


@dataclass
class Track:
    start: tuple
    end: tuple
    width: float
    layer: str
    net: int


@dataclass
class Via:
    at: tuple
    size: float
    drill: float
    net: int


@dataclass
class Zone:
    layer: str
    net: int
    outline: list


def parse(text):
    """KiCad's brackets as nested lists."""
    stack = [[]]
    for m in re.finditer(r'"((?:\\.|[^"\\])*)"|([()])|([^\s()"]+)', text):
        if m[2] == '(':
            stack.append([])
        elif m[2] == ')':
            done = stack.pop()
            stack[-1].append(done)
        else:
            stack[-1].append(m[3] if m[3] is not None else m[1])
    return stack[0][0]


def every(node, key):
    return [n for n in node if isinstance(n, list) and n and n[0] == key]


def one(node, key):
    return next(iter(every(node, key)), None)


def numbers(values):
    return [float(v) for v in values]


def turned(x, y, degrees):
    a = math.radians(degrees)
    return x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)


def circle(radius, corners):
    return [(radius * math.cos(2 * math.pi * i / corners), radius * math.sin(2 * math.pi * i / corners))
            for i in range(corners)]


def pad_outlines(pad, grow=0.0):
    """A pad's outlines round its own middle."""
    shape = pad[3]
    w, h = (v + 2 * grow for v in numbers(one(pad, 'size')[1:3]))
    if shape == 'circle':
        return [circle(w / 2, 20)]
    if shape in ('oval', 'roundrect'):
        ratio = one(pad, 'roundrect_rratio') or [0, 0.25]
        r = min(w, h) / 2 if shape == 'oval' else min(w, h) * float(ratio[1])
        corners = ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90),
                   (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270))
        return [[(x + r * math.cos(math.radians(first + a)), y + r * math.sin(math.radians(first + a)))
                 for x, y, first in corners for a in range(0, 91, 15)]]
    outlines = [[(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)]]
    if shape == 'custom':
        for polygon in every(one(pad, 'primitives') or [], 'gr_poly'):
            outlines.append([tuple(numbers(p[1:3])) for p in every(one(polygon, 'pts'), 'xy')])
    return outlines


def drill_outline(drill):
    """A hole's outline round its own middle: a circle, or a slot."""
    size = [float(v) for v in drill[1:] if isinstance(v, str) and v != 'oval']
    if not size:
        return None
    w, h = size[0], size[-1]
    r = min(w, h) / 2
    if abs(w - h) < .01:
        return circle(r, 20)
    out = []
    for x, y in circle(r, 24):
        way = 1 if (x if w > h else y) >= 0 else -1
        out.append((x + way * (w / 2 - r), y) if w > h else (x, y + way * (h / 2 - r)))
    return out


class Board:
    def __init__(self, design=DESIGN):
        self.design = Path(design)
        root = parse((self.design / f'{NAME}.kicad_pcb').read_text(encoding='utf-8'))
        edge = [numbers(one(g, k)[1:3]) for g in root if isinstance(g, list) and g[0].startswith('gr_')
                and (one(g, 'layer') or [0, 0])[1] == 'Edge.Cuts' for k in ('start', 'end', 'mid') if one(g, k)]
        self.left, self.top = min(p[0] for p in edge), min(p[1] for p in edge)
        self.width, self.height = max(p[0] for p in edge) - self.left, max(p[1] for p in edge) - self.top
        self.size = round(self.width * SCALE), round(self.height * SCALE)

        self.nets = {int(n[1]): n[2] for n in every(root, 'net')}
        self.parts, self.pads = [], []
        for footprint in every(root, 'footprint'):
            self._add_part(footprint)
        self.tracks = [Track(self._at(one(s, 'start')), self._at(one(s, 'end')), float(one(s, 'width')[1]),
                             one(s, 'layer')[1], int(one(s, 'net')[1])) for s in every(root, 'segment')]
        self.vias = [Via(self._at(one(v, 'at')), float(one(v, 'size')[1]), float(one(v, 'drill')[1]),
                         int(one(v, 'net')[1])) for v in every(root, 'via')]
        self.zones = [Zone(one(f, 'layer')[1], int(one(z, 'net')[1]),
                           [self._at(p) for p in every(one(f, 'pts'), 'xy')])
                      for z in every(root, 'zone') for f in every(z, 'filled_polygon')]

    def _at(self, node):
        return float(node[1]) - self.left, float(node[2]) - self.top

    def _add_part(self, footprint):
        at = numbers(one(footprint, 'at')[1:])
        angle = at[2] if len(at) > 2 else 0
        said = {p[1]: p[2] for p in every(footprint, 'property')}
        for text in every(footprint, 'fp_text'):
            said.setdefault({'reference': 'Reference', 'value': 'Value'}.get(text[1], text[1]), text[2])
        model = one(footprint, 'model')
        shape = os.path.splitext(os.path.basename(model[1]))[0] if model else ''
        part = Part(said.get('Reference', '?'), said.get('Value', ''), one(footprint, 'layer')[1] == 'B.Cu', shape)
        for pad in every(footprint, 'pad'):
            self._add_pad(pad, at, angle)
            if self.pads[-1].net:
                part.nets.append(self.pads[-1].net)
        self.parts.append(part)

    def _add_pad(self, pad, part_at, part_angle):
        at = numbers(one(pad, 'at')[1:])
        angle = at[2] if len(at) > 2 else 0
        x, y = turned(at[0], at[1], part_angle)
        drill, net = one(pad, 'drill'), one(pad, 'net')
        shift = one(drill, 'offset') if drill else None
        dx, dy = numbers(shift[1:3]) if shift else (0, 0)

        def placed(outline, dx=0, dy=0):
            out = []
            for u, v in outline:
                px, py = turned(u + dx, v + dy, angle)
                out.append((part_at[0] + x + px - self.left, part_at[1] + y + py - self.top))
            return out

        hole = drill_outline(drill) if drill else None
        layers = one(pad, 'layers') or one(pad, 'layer')
        self.pads.append(Pad(len(self.parts), pad[1], int(net[1]) if net else 0, layers[1:] if layers else [],
                             [placed(o, dx, dy) for o in pad_outlines(pad)],
                             [placed(o, dx, dy) for o in pad_outlines(pad, .05)],
                             pad[2] != 'np_thru_hole', placed(hole) if hole else None))

    # Pictures: one byte a pixel, 255 where there is something.

    def _canvas(self):
        image = Image.new('L', self.size, 0)
        return image, ImageDraw.Draw(image)

    def copper(self, layer, zones=True):
        """A layer's copper, with or without the areas that are filled."""
        image, draw = self._canvas()
        for zone in self.zones if zones else []:
            if zone.layer == layer and len(zone.outline) > 2:
                draw.polygon(scaled(zone.outline), fill=255)
        for track in self.tracks:
            if track.layer == layer:
                stroke(draw, *scaled((track.start, track.end)), track.width * SCALE, 255)
        for via in self.vias:
            dot(draw, scaled([via.at])[0], via.size / 2 * SCALE, 255)
        for pad in self.pads:
            if pad.on(layer) and pad.plated:
                for outline in pad.outlines:
                    draw.polygon(scaled(outline), fill=255)
        return image

    def openings(self, layer):
        image, draw = self._canvas()
        for pad in self.pads:
            if pad.on(layer):
                for outline in pad.openings:
                    draw.polygon(scaled(outline), fill=255)
        return image

    def holes(self, vias=False):
        image, draw = self._canvas()
        for pad in self.pads:
            if pad.drill:
                draw.polygon(scaled(pad.drill), fill=255)
        for via in self.vias if vias else []:
            dot(draw, scaled([via.at])[0], via.drill / 2 * SCALE, 255)
        return image

    def printed(self, layer):
        """What a Gerber file prints."""
        folder = self.design / 'Gerbers'
        text = (folder / f'{NAME}-{layer}.gbr').read_text(encoding='utf-8')
        unit = 10 ** int(re.search(r'%FSLAX(\d)(\d)', text)[2])
        edge = (folder / f'{NAME}-Edge_Cuts.gbr').read_text()
        left = min(int(v) / unit for v in re.findall(r'X(-?\d+)Y', edge))
        top = max(int(v) / unit for v in re.findall(r'Y(-?\d+)', edge))
        image, draw = self._canvas()
        Gerber(draw, unit, lambda p: ((p[0] - left) * SCALE, (top - p[1]) * SCALE)).draw(text)
        return image

    def face(self, side):
        """The bare board from one side ('F' or 'B'), seen through from the front."""
        copper, openings = self.copper(f'{side}.Cu'), self.openings(f'{side}.Mask')
        ink = ImageChops.multiply(self.printed(f'{side}_Silkscreen'), ImageChops.invert(openings))
        image = Image.new('RGB', self.size, MASK)
        image.paste(MASK_ON_COPPER, mask=copper)
        image.paste(LAMINATE, mask=openings)
        image.paste(GOLD, mask=ImageChops.multiply(copper, openings))
        image.paste(INK, mask=ink)
        image.paste(HOLE, mask=self.holes())
        return image


def scaled(points):
    return [(x * SCALE, y * SCALE) for x, y in points]


def dot(draw, at, radius, fill):
    draw.ellipse([at[0] - radius, at[1] - radius, at[0] + radius, at[1] + radius], fill=fill)


def stroke(draw, start, end, width, fill):
    """A line with round ends."""
    draw.line([start, end], fill=fill, width=max(1, round(width)))
    dot(draw, start, width / 2, fill)
    dot(draw, end, width / 2, fill)


class Gerber:
    """Draws a Gerber file. `place` turns its millimetres into pixels."""

    def __init__(self, draw, unit, place):
        self.canvas, self.unit, self.place = draw, unit, place
        self.apertures, self.aperture = {}, None
        self.at, self.region, self.mode, self.fill = (0, 0), None, 1, 255

    def draw(self, text):
        for m in re.finditer(r'%ADD(\d+)(\w+),?([^*]*)\*%', text):
            self.apertures[m[1]] = m[2], [float(v) for v in m[3].split('X') if v]
        body = re.sub(r'%[^%]*%', lambda m: m[0] if m[0].startswith('%LP') else '', text)
        for command in re.findall(r'%LP[DC]\*%|[^*%\n]+\*', body):
            if command.startswith('%LP'):
                self.fill = 255 if command[3] == 'D' else 0
            else:
                self._do(command[:-1])

    def _do(self, command):
        if command.startswith('G04'):
            return
        if command in ('G36', 'G37'):
            self._close()
            self.region = [] if command == 'G36' else None
            return
        chosen = re.fullmatch(r'(?:G54)?D(\d\d+)', command)
        if chosen:
            self.aperture = self.apertures[chosen[1]]
            return
        for mode in re.findall(r'G0?([123])(?!\d)', command):
            self.mode = int(mode)
        m = re.search(r'(?:X(-?\d+))?(?:Y(-?\d+))?(?:I(-?\d+))?(?:J(-?\d+))?D0?([123])$', command)
        if not m:
            return
        to = (int(m[1]) / self.unit if m[1] else self.at[0], int(m[2]) / self.unit if m[2] else self.at[1])
        if m[5] == '1':
            middle = self.at[0] + int(m[3] or 0) / self.unit, self.at[1] + int(m[4] or 0) / self.unit
            self._line([self.at, to] if self.mode == 1 else self._arc(to, middle))
        elif m[5] == '2' and self.region is not None:
            self._close()
            self.region = []
        elif m[5] == '3' and self.aperture and self.aperture[1]:
            self._flash(to)
        self.at = to

    def _close(self):
        if self.region and len(self.region) > 2:
            self.canvas.polygon(self.region, fill=self.fill)

    def _arc(self, to, middle):
        cx, cy = middle
        r = math.hypot(self.at[0] - cx, self.at[1] - cy)
        first, last = (math.atan2(p[1] - cy, p[0] - cx) for p in (self.at, to))
        if self.mode == 3 and last <= first + 1e-9:
            last += 2 * math.pi
        if self.mode == 2 and last >= first - 1e-9:
            last -= 2 * math.pi
        steps = max(4, int(abs(last - first) * 8))
        angles = [first + (last - first) * i / steps for i in range(steps + 1)]
        return [(cx + r * math.cos(a), cy + r * math.sin(a)) for a in angles]

    def _line(self, points):
        points = [self.place(p) for p in points]
        if self.region is not None:
            self.region += points[1:] if self.region else points
            return
        width = self.aperture[1][0] * SCALE if self.aperture and self.aperture[1] else 2
        for start, end in zip(points, points[1:]):
            stroke(self.canvas, start, end, width, self.fill)

    def _flash(self, at):
        kind, size = self.aperture
        x, y = self.place(at)
        w = size[0] / 2 * SCALE
        h = size[1] / 2 * SCALE if kind != 'C' and len(size) > 1 else w
        shape = self.canvas.ellipse if kind == 'C' else self.canvas.rectangle
        shape([x - w, y - h, x + w, y + h], fill=self.fill)


def box(points):
    """Left, bottom, right, top with y up, as the render has it."""
    xs, ys = [p[0] for p in points], [-p[1] for p in points]
    return [min(xs), min(ys), max(xs), max(ys)]


def main():
    board = Board()
    OUT.mkdir(parents=True, exist_ok=True)
    board.face('F').save(OUT / 'top.png')
    board.face('B').transpose(Image.Transpose.FLIP_LEFT_RIGHT).save(OUT / 'bottom.png')
    pads = [{'ref': board.parts[p.part].ref, 'pin': p.pin, 'box': box([c for o in p.outlines for c in o]),
             'drill': box(p.drill) if p.drill else None, 'plated': p.plated} for p in board.pads]
    parts = [{'ref': p.ref, 'value': p.value, 'back': p.back, 'shape': p.shape} for p in board.parts]
    (OUT / 'board.json').write_text(json.dumps(
        {'width': board.width, 'height': board.height, 'parts': parts, 'pads': pads}))
    print(f'{board.width:g} x {board.height:g} mm, {len(parts)} parts, {len(pads)} pads, {len(board.tracks)} tracks')


if __name__ == '__main__':
    main()
