"""Makes src/data/BoardWires.cpp: each wire's tracks, what each part does and
what it is joined to.

A net is what KiCad calls all the copper that is one wire. A small part with
two legs, such as a resistor in a line, passes a wire on: what is joined
through it counts as joined.
"""
import json
import math
import re
from collections import Counter, defaultdict

from board import PROJECT, Board, Track, Via
from names import NAMES

TARGET = PROJECT / 'src/data/BoardWires.cpp'
NOTICE = """\
// SPDX-License-Identifier: CERN-OHL-S-2.0
//
// The wires of the ESP32-P4-PC revision D, designed by Olimex Ltd:
// https://github.com/OLIMEX/ESP32-P4-PC
// Made by tools/nets.py, which turns Olimex's design into tables and adds the
// parts' names (January 2027). CREDITS.md says more.
"""
LAYERS = {'F.Cu': 'Top', 'In1.Cu': 'Power', 'In2.Cu': 'Ground', 'B.Cu': 'Bottom'}
SUPPLIES = r'^(GND|GNDA|\+|VBAT|VCC|VDD|LT8912_V|/VD|/ESP_LDO|/3\.3V|/\+)'
GROUND = ('GND', 'GNDA')
LIGHTS = {'USER_LED1': 'what your program wants', 'CHARGE1': 'that the battery charges',
          'PWR1': 'that the board has power', 'ACT/SUS1': 'USB at work'}

# How far a part's ground is followed from its pads, in millimetres.
REACH = 3


def unique(values):
    return list(dict.fromkeys(values))


class Wires:
    """What is joined to what."""

    def __init__(self, board):
        self.nets = board.nets
        self.parts = {p.ref: p for p in board.parts}
        # Left, bottom, right, top of the parts that are fitted, y up.
        self.areas = {ref: p['area'] for ref, p in json.loads(
            (PROJECT / 'tools/parts.json').read_text()).items()}
        self.index = {ref: i for i, ref in enumerate(self.areas)}
        self.on = defaultdict(list)
        for part in board.parts:
            for net in part.nets:
                self.on[net].append(part.ref)
        self.supplies = {n for n, name in self.nets.items()
                         if n == 0 or len(self.on[n]) > 8 or re.match(SUPPLIES, name)}

    def fitted(self, ref):
        return ref in self.index

    def signals(self, ref):
        return [n for n in unique(self.parts[ref].nets) if n not in self.supplies]

    def passes_on(self, ref):
        return (ref not in NAMES and self.fitted(ref) and len(self.parts[ref].nets) == 2
                and re.match(r'(R|L|C|FB|RM)\d*', ref))

    def through(self, net, seen=None):
        """A net and those it goes on in, through the small parts in its line."""
        seen = [net] if seen is None else seen
        for ref in self.on[net]:
            others = [n for n in self.parts[ref].nets if n != net]
            if self.passes_on(ref) and len(others) == 1 and others[0] not in self.supplies and others[0] not in seen:
                seen.append(others[0])
                self.through(others[0], seen)
        return seen

    def lit(self, ref):
        """The nets that light up for a part."""
        out = []
        for net in self.signals(ref):
            if len(self.on[net]) > 1 and net not in out:
                out += [n for n in (self.through(net) if ref in NAMES else [net]) if n not in out]
        return out

    def joined(self, ref):
        """The main parts a part is joined to, and by how many wires."""
        count = Counter()
        for net in self.signals(ref):
            far = {r for n in self.through(net) for r in self.on[n] if r != ref and r in NAMES and self.fitted(r)}
            # In the board's order, so that the same files always give the same text.
            count.update(sorted(far, key=self.index.get))
        return count.most_common()

    def describe(self, ref):
        """A part's title, and what it does."""
        if ref in NAMES:
            return NAMES[ref]
        part = self.parts[ref]
        kind = re.match(r'[A-Z]+', ref)[0]
        value = re.sub(r'\(.*', '', part.value.split('/')[0])
        value = re.sub(r'(?<=\d)(nF|uF|pF|uH|nH|MHz)', r' \1', value)
        signals = self.signals(ref)
        if kind == 'C':
            title = value + ' capacitor' if re.search(r'\d', value) else 'Capacitor'
            return title, self._capacitor(ref, value, signals)
        if kind == 'RM' and re.match(r'RA?\d*|RA0805', value):
            return ('Four resistors in one',
                    'Hold four wires at a known level' if len(signals) < 8 else 'Slow four signals a little')
        if kind == 'R' and re.search(r'\d', value):
            return self._resistor(value, signals)
        if kind in ('R', 'RM'):
            return 'Resistor', 'Sets a level or slows a signal'
        if kind in ('L', 'FB'):
            if 'OHM' in value:
                return 'Ferrite bead', 'Keeps noise out of the power'
            return value + ' coil', 'Part of a power supply'
        if kind == 'D':
            return value, 'Lets current through one way'
        if kind in ('FET', 'Q'):
            return value, 'A small signal switches it on and off'
        if kind == 'TVS':
            return value, 'Takes the shock of static electricity'
        if any(word in ref for word in ('LED', 'PWR', 'ACT', 'CHARGE')):
            return 'Light', 'Shows ' + LIGHTS.get(ref, 'activity')
        return value, ''

    def _capacitor(self, ref, value, signals):
        if any(re.match(r'Q\d', r) and r != ref and 'Hz' in self.parts[r].value
               for n in signals for r in self.on[n]):
            return 'Keeps the crystal on its beat'
        if value.endswith('pF'):
            feedback = any('FB' in self.nets[n] for n in self.parts[ref].nets)
            return 'Helps a supply answer quickly' if feedback else 'Calms a fast signal'
        if len(signals) == 2:
            return 'Lets a signal by, holds steady current back'
        if ' uF' in value:
            return 'Takes the ripples out of a supply'
        return 'Holds a little charge close to where it is used'

    @staticmethod
    def _resistor(value, signals):
        title = value
        for letter, unit in (('R', 'ohm'), ('k', 'kohm'), ('M', 'Mohm')):
            title = re.sub(rf'(?<=\d){letter}$', f' {unit}', title)
        title += ' resistor'
        if value == '0R':
            return title, 'A bridge: joins two wires'
        if len(signals) == 2 and re.fullmatch(r'[\d.]+R', value):
            return title, 'Runs along a signal and calms it'
        if len(signals) == 1:
            return title, 'Holds a wire at a known level'
        return title, 'Limits what flows between two wires'

    def name(self, net):
        """A net's name as the panel shows it."""
        name = self.nets[net].replace('{slash}', '/').replace('\\\\', ' ').lstrip('/')
        unnamed = re.match(r'Net-\((\S+?)-(.*)\)$', name)
        return unnamed[2] if unnamed else name


def inside(outline, x, y):
    within = False
    for (x0, y0), (x1, y1) in zip([outline[-1]] + outline[:-1], outline):
        if (y0 > y) != (y1 > y) and x < (x1 - x0) * (y - y0) / (y1 - y0) + x0:
            within = not within
    return within


class Copper:
    """The nets' tracks, in the order they are written."""

    def __init__(self, board, wires):
        self.board, self.wires = board, wires
        # A written line, and what of the board it is.
        self.lines, self.made = [], []
        # For each net that is written: its first line and how many.
        self.spans, self.places = [], {}

    def add(self, net):
        """Writes a net, if it is not yet, and says which it is."""
        if net in self.places:
            return self.places[net]
        self.places[net] = len(self.spans)
        first = len(self.lines)
        for track in self.board.tracks:
            if track.net == net:
                self._line(track, *track.start, *track.end, track.width, LAYERS[track.layer])
        for via in self.board.vias:
            if via.net == net:
                self._line(via, *via.at, *via.at, via.size, 'Through')
        for pad in self.board.pads:
            if pad.net == net and pad.plated:
                self._pad(pad)
        self.spans.append((net, first, len(self.lines) - first))
        return self.places[net]

    def _line(self, of, x0, y0, x1, y1, width, layer, square=False):
        numbers = ', '.join(str(int(round(v * 100))) for v in (x0, y0, x1, y1, width))
        self.lines.append(f'{{ {numbers}, Layer::{layer}, {boolean(square)} }}')
        self.made.append(of)

    def _pad(self, pad):
        """A pad as a line along its longer side, as wide as the shorter one."""
        outline = pad.outlines[0]
        pairs = list(zip(outline, outline[1:] + outline[:1]))
        # The last of the longest sides.
        start, end = max(reversed(pairs), key=lambda p: math.dist(*p))
        length = math.dist(start, end) or 1
        ux, uy = (end[0] - start[0]) / length, (end[1] - start[1]) / length
        along = [x * ux + y * uy for x, y in outline]
        across = [-x * uy + y * ux for x, y in outline]
        long, wide = max(along) - min(along), max(across) - min(across)
        u, v = (max(along) + min(along)) / 2, (max(across) + min(across)) / 2
        if wide > long:
            ux, uy, long, wide, u, v = -uy, ux, wide, long, v, -u
        x, y, half = u * ux - v * uy, u * uy + v * ux, max(0, (long - wide) / 2)
        area = abs(sum(a[0] * b[1] - b[0] * a[1] for a, b in pairs)) / 2
        front, back = pad.on('F.Cu'), pad.on('B.Cu')
        self._line(pad, x - ux * half, y - uy * half, x + ux * half, y + uy * half, wide,
                   'Through' if front and back else 'Top' if front else 'Bottom', area > .93 * long * wide)

    def grounds(self, ref, first):
        """A part's own ground: its pads, and the tracks from them to where they
        go down into the board. Not what lies under it: that is hidden, or would
        hide it. The ground's nets are those from `first` on."""
        earth = {i: self.made[i] for _, start, count in self.spans[first:] for i in range(start, start + count)}
        pads = {i: p for i, p in earth.items()
                if not isinstance(p, (Track, Via)) and self.board.parts[p.part].ref == ref}
        left, bottom, right, top = self.wires.areas[ref]

        def covered(at):
            return left < at[0] < right and bottom < -at[1] < top

        middle = (left + right) / 2, -(bottom + top) / 2
        hidden = set()
        if len(pads) > 1 and (ref not in NAMES or ref[0] == 'U'):
            hidden = {p.pin for p in pads.values() if inside(p.outlines[0], *middle)}
        under = [p for p in pads.values() if p.pin in hidden]
        out = [i for i, p in pads.items() if p.pin not in hidden]
        for pad in [pads[i] for i in out]:
            out += [i for i in sorted(self._followed(pad, earth, under, covered)) if i not in out]
        return out

    @staticmethod
    def _followed(pad, earth, under, covered):
        def ends(line):
            return (line.at,) if isinstance(line, Via) else (line.start, line.end)

        def near(a, b):
            return math.dist(a, b) < .02

        lines = {i: line for i, line in earth.items() if isinstance(line, (Track, Via))}
        todo = [(at, 0) for line in lines.values() if isinstance(line, Track) and pad.on(line.layer)
                for at in ends(line) if inside(pad.outlines[0], *at)]
        went = set()
        while todo:
            at, far = todo.pop()
            for i, line in lines.items():
                if i in went or not any(near(at, e) for e in ends(line)) or all(covered(e) for e in ends(line)):
                    continue
                if isinstance(line, Via):
                    went.add(i)
                    continue
                if not pad.on(line.layer) or any(inside(p.outlines[0], *e) for p in under for e in ends(line)):
                    continue
                length = far + math.dist(line.start, line.end)
                if length <= REACH:
                    went.add(i)
                    todo.append((line.end if near(at, line.start) else line.start, length))
        return went


def boolean(value):
    return 'true' if value else 'false'


def text(value):
    value = value.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')
    return f'"{value}"'


class Lists:
    """All the lists of numbers in one, of which each is a part."""

    def __init__(self):
        self.numbers = []

    def add(self, numbers):
        first = len(self.numbers)
        self.numbers += numbers
        return f'{{ kLists + {first}, {len(numbers)} }}'

    def rows(self):
        return [', '.join(map(str, self.numbers[i:i + 24])) for i in range(0, len(self.numbers), 24)]


def joined_text(wires, ref):
    joined = wires.joined(ref)
    if ref not in NAMES:
        names = unique(NAMES[r][0] for r, _ in joined[:2])
        return 'Between ' + ' and '.join(names) if names else ''
    lines = [f"{NAMES[r][0]}, {n} wire{'' if n == 1 else 's'}" for r, n in joined[:4]]
    if len(joined) > 4:
        lines.append(f'and {len(joined) - 4} more')
    return '\n'.join(lines)


def table(kind, name, rows):
    return f'static constexpr {kind} {name}[] = {{\n' + ''.join(f'    {r},\n' for r in rows) + '};\n\n'


def main():
    board = Board()
    wires = Wires(board)
    copper, lists = Copper(board, wires), Lists()

    of_part = {ref: [copper.add(n) for n in wires.lit(ref)] for ref in wires.index}
    # Every other net too, for a click on a wire, and the supplies; the ground last.
    for net, name in sorted(wires.nets.items()):
        if net and name not in GROUND and len(wires.on[net]) > 1:
            copper.add(net)
    ground = len(copper.spans)
    for net, name in sorted(wires.nets.items()):
        if name in GROUND:
            copper.add(net)

    nets = []
    for net, first, count in copper.spans:
        on = [wires.index[r] for r in unique(wires.on[net]) if wires.fitted(r)]
        nets.append(f'{{ {text(wires.name(net))}, {{ kTracks + {first}, {count} }}, {lists.add(on)} }}')

    parts = []
    for ref, (left, bottom, right, top) in wires.areas.items():
        part = wires.parts[ref]
        title, does = wires.describe(ref)
        power = [wires.nets[n].lstrip('/') for n in unique(part.nets)
                 if n in wires.supplies and wires.nets[n] not in GROUND]
        lit = sorted({wires.index[r] for n in wires.lit(ref) for r in wires.on[n] if wires.fitted(r)}
                     | {wires.index[ref]})
        said = ', '.join(text(t) for t in (ref, title, does, joined_text(wires, ref), ', '.join(power[:2])))
        box = ', '.join(f'{v + 0.0:.3f}f' for v in (left, -top, right, -bottom))
        parts.append(f'{{ {said}, {boolean(part.back)}, {{ {box} }}, {lists.add(of_part[ref])}, {lists.add(lit)}, '
                     f'{lists.add(copper.grounds(ref, ground))} }}')

    with TARGET.open('w', newline='\n') as out:
        out.write(NOTICE)
        out.write('#include "data/BoardData.h"\n\n')
        out.write(table('BoardTrack', 'kTracks', copper.lines) + table('uint16_t', 'kLists', lists.rows()))
        out.write(table('BoardNet', 'kNets', nets) + table('BoardPart', 'kParts', parts))
        for kind, name in (('BoardTrack', 'Tracks'), ('BoardNet', 'Nets'), ('BoardPart', 'Parts')):
            out.write(f'constinit const std::span<const {kind}> kBoard{name} = k{name};\n')
        out.write(f'constinit const int kBoardGround = {ground};\n')
    print(f'{len(parts)} parts, {len(nets)} nets, {len(copper.lines)} tracks')


if __name__ == '__main__':
    main()
