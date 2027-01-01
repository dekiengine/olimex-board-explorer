"""The board's parts, drawn for the map: shapes of our own, not the makers' 3D models.

Each part is built at its place, as if on the front of the board and seen from
above (millimetres; x right, y up, z towards the eye, 0 the board's surface),
and turned over when it is on the back. How large it is comes from parts.json,
where its legs are from the board's own pads.
"""
import math

import bmesh
import bpy

# How thick the board is.
BOARD = 1.56

# Colour, roughness and how much of a metal.
CHIP, BLACK, DARK = ((.030, .031, .034), .42, 0), ((.016, .016, .018), .45, 0), ((.003, .003, .004), .8, 0)
STEEL, TIN, GOLD = ((.80, .81, .83), .28, .95), ((.80, .81, .83), .28, .9), ((.85, .60, .25), .28, .95)
CREAM, LIGHT_CREAM = ((.60, .57, .49), .5, 0), ((.72, .69, .61), .5, 0)
BEIGE, DARK_BEIGE = ((.66, .50, .29), .5, 0), ((.40, .29, .15), .6, 0)
CERAMIC, WHITE, GREY = ((.42, .34, .22), .5, 0), ((.72, .71, .68), .5, 0), ((.10, .10, .105), .45, 0)
BLUE, BROWN, RESISTOR = ((.02, .05, .16), .4, 0), ((.20, .115, .070), .45, 0), ((.022, .022, .025), .35, 0)
LENS = {'G': ((.02, .50, .05), .25, 0), 'R': ((.70, .02, .02), .25, 0), 'Y': ((.75, .62, .02), .25, 0)}


class Builder:
    """Puts shapes into a Blender scene. `material` makes a material of a look."""

    def __init__(self, scene, material):
        self.scene, self.material = scene, material
        self.ref, self.back = '', False

    def _add(self, bm, look):
        if self.back:
            for v in bm.verts:
                v.co.z = -BOARD - v.co.z
            bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
        mesh = bpy.data.meshes.new(self.ref)
        bm.to_mesh(mesh)
        bm.free()
        mesh.materials.append(self.material(look))
        self.scene.collection.objects.link(bpy.data.objects.new(self.ref, mesh))

    def prism(self, outline, z0, z1, look, bevel=.05, round_sides=False):
        """An outline (anticlockwise) from z0 up to z1, its upper edges rounded."""
        bm = bmesh.new()
        low = [bm.verts.new((x, y, z0)) for x, y in outline]
        high = [bm.verts.new((x, y, z1)) for x, y in outline]
        n = len(outline)
        bm.faces.new(low[::-1])
        top = bm.faces.new(high)
        sides = [bm.faces.new((low[i], low[(i + 1) % n], high[(i + 1) % n], high[i])) for i in range(n)]
        bm.normal_update()
        edges = list(top.edges)
        if not round_sides:
            edges += [e for e in bm.edges if e.verts[0].co.z != e.verts[1].co.z]
        else:
            for f in sides:
                f.smooth = True
        if bevel:
            r = bmesh.ops.bevel(bm, geom=edges, offset=min(bevel, (z1 - z0) * .45), segments=4, affect='EDGES',
                                profile=.5, clamp_overlap=True)
            for f in r['faces']:
                f.smooth = True
        self._add(bm, look)

    def box(self, x0, y0, z0, x1, y1, z1, look, bevel=.05):
        self.prism([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], z0, z1, look, bevel)

    def flat(self, outline, z, look):
        """A thin thing on a surface: a slot, a mark."""
        bm = bmesh.new()
        bm.faces.new([bm.verts.new((x, y, z)) for x, y in outline])
        self._add(bm, look)

    def rect(self, x0, y0, x1, y1, z, look, radius=0):
        self.flat(rounded(x0, y0, x1, y1, radius) if radius else [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], z, look)

    def disc(self, x, y, r, z0, z1, look, bevel=.1, n=72):
        self.prism(ring(x, y, r, n), z0, z1, look, bevel, round_sides=True)

    def rod(self, x, y0, y1, z, r, look, n=48):
        """A cylinder lying along y."""
        bm = bmesh.new()
        ends = [[bm.verts.new((x + r * math.cos(2 * math.pi * i / n), y, z + r * math.sin(2 * math.pi * i / n)))
                 for i in range(n)] for y in (y0, y1)]
        for i in range(n):
            bm.faces.new((ends[0][i], ends[0][(i + 1) % n], ends[1][(i + 1) % n], ends[1][i])).smooth = True
        bm.faces.new(ends[0])
        bm.faces.new(ends[1][::-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        self._add(bm, look)

    def leg(self, tip, inward, length, width, height, look=TIN, thick=.13):
        """A bent leg: its foot on the pad, its shoulder in the body."""
        ix, iy = inward
        path = [(0, 0), (length * .42, 0), (length * .62, height), (length, height)]
        bm = bmesh.new()
        rows = []
        for along, z in path:
            x, y = tip[0] + ix * along, tip[1] + iy * along
            a, b = (x - iy * width / 2, y + ix * width / 2), (x + iy * width / 2, y - ix * width / 2)
            rows.append([bm.verts.new((*a, z + thick)), bm.verts.new((*b, z + thick)), bm.verts.new((*b, z)),
                         bm.verts.new((*a, z))])
        for p, q in zip(rows, rows[1:]):
            for i in range(4):
                bm.faces.new((p[i], p[(i + 1) % 4], q[(i + 1) % 4], q[i]))
        bm.faces.new(rows[0][::-1])
        bm.faces.new(rows[-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        self._add(bm, look)


def ring(x, y, r, n):
    return [(x + r * math.cos(2 * math.pi * i / n), y + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def rounded(x0, y0, x1, y1, r, n=8):
    out = []
    for cx, cy, start in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
        out += [(cx + r * math.cos(math.radians(start + 90 * i / n)), cy + r * math.sin(math.radians(start + 90 * i / n)))
                for i in range(n + 1)]
    return out


def middle(pad):
    x0, y0, x1, y1 = pad['box']
    return (x0 + x1) / 2, (y0 + y1) / 2


def legs_along_x(pads):
    """Whether the legs point left and right: then they stand in two columns."""
    columns, rows = {round(middle(p)[0], 1) for p in pads}, {round(middle(p)[1], 1) for p in pads}
    return len(columns) < len(rows)


def two_ended(b, box, pads, body, height, cap, metal=TIN, bevel=.05):
    """A body with a metal cap at each end: resistors, capacitors, coils."""
    x0, y0, _, x1, y1, _ = box
    if x1 - x0 > y1 - y0:
        b.box(x0 + cap * .6, y0 + .015, 0, x1 - cap * .6, y1 - .015, height - .015, body, bevel)
        b.box(x0, y0, 0, x0 + cap, y1, height, metal, bevel)
        b.box(x1 - cap, y0, 0, x1, y1, height, metal, bevel)
    else:
        b.box(x0 + .015, y0 + cap * .6, 0, x1 - .015, y1 - cap * .6, height - .015, body, bevel)
        b.box(x0, y0, 0, x1, y0 + cap, height, metal, bevel)
        b.box(x0, y1 - cap, 0, x1, y1, height, metal, bevel)


def light(b, box, pads, colour):
    x0, y0, _, x1, y1, _ = box
    two_ended(b, box, pads, WHITE, .34, .34, GOLD, .02)
    if x1 - x0 > y1 - y0:
        b.box(x0 + .40, y0 + .03, .2, x1 - .40, y1 - .03, .62, LENS[colour], .05)
    else:
        b.box(x0 + .03, y0 + .40, .2, x1 - .03, y1 - .40, .62, LENS[colour], .05)


def legged(b, box, pads, inset, dot=True, wide=None, look=CHIP):
    """A chip on bent legs at two of its sides."""
    x0, y0, _, x1, y1, z1 = box
    along_x = legs_along_x(pads)
    body = (x0 + inset, y0 + .02, x1 - inset, y1 - .02) if along_x else (x0 + .02, y0 + inset, x1 - .02, y1 - inset)
    b.box(body[0], body[1], .1, body[2], body[3], z1, look, .07)
    for p in pads:
        x, y = middle(p)
        width = (p['box'][3] - p['box'][1] if along_x else p['box'][2] - p['box'][0]) * .72
        if wide and p['pin'] == wide[0]:
            width = wide[1]
        if along_x:
            left = x < (x0 + x1) / 2
            b.leg((x0 if left else x1, y), (1 if left else -1, 0), inset + .05, width, z1 * .45)
        else:
            low = y < (y0 + y1) / 2
            b.leg((x, y0 if low else y1), (0, 1 if low else -1), inset + .05, width, z1 * .45)
    if dot:
        first(b, body, pads, z1, min(body[2] - body[0], body[3] - body[1]))


def first(b, body, pads, z, size):
    """The mark at pin 1."""
    one = next((middle(p) for p in pads if p['pin'] == '1'), None)
    if one:
        r = min(.045 * size + .05, .28)
        edge = r * 2.3
        x = min(max(one[0], body[0] + edge), body[2] - edge)
        y = min(max(one[1], body[1] + edge), body[3] - edge)
        b.flat(ring(x, y, r, 32), z + .004, WHITE)


def no_legs(b, box, pads):
    x0, y0, _, x1, y1, z1 = box
    b.box(x0 + .05, y0 + .05, 0, x1 - .05, y1 - .05, z1, CHIP, .06)
    first(b, (x0, y0, x1, y1), pads, z1, x1 - x0)


def crystal(b, box, pads):
    x0, y0, _, x1, y1, z1 = box
    b.box(x0, y0, 0, x1, y1, z1 * .62, CERAMIC, .08)
    b.box(x0 + .22, y0 + .22, z1 * .5, x1 - .22, y1 - .22, z1, STEEL, .09)


def diode(b, box, pads):
    x0, y0, _, x1, y1, z1 = box
    along_x = x1 - x0 > y1 - y0
    one = next(middle(p) for p in pads if p['pin'] in ('1', 'K'))
    if along_x:
        b.box(x0 + .45, y0, .1, x1 - .45, y1, z1, GREY, .12)
        for tip, way in (((x0, (y0 + y1) / 2), 1), ((x1, (y0 + y1) / 2), -1)):
            b.leg(tip, (way, 0), .6, (y1 - y0) * .55, z1 * .35)
        at = x0 + .75 if one[0] < (x0 + x1) / 2 else x1 - 1.1
        b.rect(at, y0 + .1, at + .35, y1 - .1, z1 + .004, WHITE)
    else:
        b.box(x0, y0 + .45, .1, x1, y1 - .45, z1, GREY, .12)
        for tip, way in ((((x0 + x1) / 2, y0), 1), (((x0 + x1) / 2, y1), -1)):
            b.leg(tip, (0, way), .6, (x1 - x0) * .55, z1 * .35)
        at = y0 + .75 if one[1] < (y0 + y1) / 2 else y1 - 1.1
        b.rect(x0 + .1, at, x1 - .1, at + .35, z1 + .004, WHITE)


def resistor_row(b, box, pads):
    x0, y0, _, x1, y1, z1 = box
    along_x = legs_along_x(pads)
    b.box(x0 + .02, y0 + .02, 0, x1 - .02, y1 - .02, z1, RESISTOR, .04)
    for p in pads:
        x, y = middle(p)
        if along_x:
            left = x < (x0 + x1) / 2
            b.box(x0 if left else x1 - .2, y - .14, 0, x0 + .2 if left else x1, y + .14, z1 + .02, TIN, .03)
        else:
            low = y < (y0 + y1) / 2
            b.box(x - .14, y0 if low else y1 - .2, 0, x + .14, y0 + .2 if low else y1, z1 + .02, TIN, .03)


def power_coil(b, box, pads):
    x0, y0, _, x1, y1, z1 = box
    c = .55
    b.prism([(x0 + c, y0), (x1 - c, y0), (x1, y0 + c), (x1, y1 - c), (x1 - c, y1), (x0 + c, y1), (x0, y1 - c),
             (x0, y0 + c)], 0, z1 - .1, GREY, .08)
    x, y, r = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2
    b.flat(ring(x, y, r * .84, 64), z1 - .095, DARK)
    b.disc(x, y, r * .76, z1 - .5, z1, GREY, .08)


def can(b, box, pads):
    """The round capacitor: an aluminium can in a blue sleeve."""
    x0, y0, _, x1, y1, _ = box
    x, y, r = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2
    b.disc(x, y, r, 0, 11.8, BLUE, .45, 128)
    b.disc(x, y, r * .87, 11.0, 11.86, STEEL, .12, 128)
    for a in (0, 90):
        dx, dy = math.cos(math.radians(a)), math.sin(math.radians(a))
        l, w = r * .5, .035
        b.flat([(x - dx * l - dy * w, y - dy * l + dx * w), (x - dx * l + dy * w, y - dy * l - dx * w),
                (x + dx * l + dy * w, y + dy * l - dx * w), (x + dx * l - dy * w, y + dy * l + dx * w)], 11.87, GREY)


def button(b, box, pads):
    x0, y0, _, x1, y1, _ = box
    x, y = (x0 + x1) / 2, (y0 + y1) / 2
    for p in pads:
        px, py = middle(p)
        b.box(x0 if px < x else x1 - 1.0, py - .3, 0, x0 + 1.0 if px < x else x1, py + .3, .22, TIN, .04)
    b.box(x0 + .65, y0, 0, x1 - .65, y1, 1.55, BLACK, .15)
    b.box(x0 + .72, y0 + .07, 1.0, x1 - .72, y1 - .07, 1.7, STEEL, .14)
    for cx in (x0 + 1.12, x1 - 1.12):
        for cy in (y0 + .45, y1 - .45):
            b.flat(ring(cx, cy, .17, 24), 1.704, GREY)
    b.flat(rounded(x - 1.0, y - .78, x + 1.0, y + .78, .76), 1.705, DARK)
    b.prism(rounded(x - .88, y - .66, x + .88, y + .66, .64), 1.6, 2.4, BLACK, .18, round_sides=True)


def spring(b, x, y_root, y_tip, wide_root, wide_tip, z, gap=.28):
    """A spring cut out of a steel shell: the slot around it, and the tongue, which goes down into it."""
    way = 1 if y_tip > y_root else -1
    end = y_tip + way * gap
    r, t = wide_root / 2, wide_tip / 2
    slot = [(x - r - gap, y_root), (x + r + gap, y_root), (x + t + gap, end), (x - t - gap, end)]
    tongue = [(x - r, y_root - way * .02), (x + r, y_root - way * .02), (x + t, y_tip), (x - t, y_tip)]
    if way < 0:
        slot, tongue = slot[::-1], tongue[::-1]
    b.flat(slot, z + .004, DARK)
    b.flat(tongue, z + .010, STEEL)


def usb_a(b, box, pads):
    x0, y0, x1, y1, top = box[0] + 1.0, -90.5, box[3] - 1.0, -73.1, 15.8
    b.box(x0 - .55, y0 + .05, .4, x1 + .55, y0 + .5, top + .25, STEEL, .1)
    b.box(x0, y0, 0, x1, y1, top, STEEL, .32)
    for x in (x0 + (x1 - x0) * .27, x0 + (x1 - x0) * .73):
        spring(b, x, y0 + 8.4, y0 + 2.3, 1.15, 2.1, top, .38)
    b.rect(x0 + .9, y1 - .95, x1 - .9, y1 - .82, top + .004, GREY)
    for x in ((x0 * .78 + x1 * .22), (x0 * .22 + x1 * .78)):
        b.rect(x - .55, y1 - .9, x + .55, y1 - .25, top + .006, GREY)


def network(b, box, pads):
    x0, y0, x1, y1, top = 1.45, -21.7, 17.55, -.15, 13.6
    b.box(x0, y0, 0, x1, y1, top, STEEL, .3)
    for x in (x0 + 4.2, x1 - 4.2):
        spring(b, x, y1 - 8.6, y1 - 1.3, 1.5, 2.3, top, .42)
    b.rect(x0 + .8, y0 + 1.0, x1 - .8, y0 + 1.15, top + .004, GREY)
    for x in (x0 + 3.2, x1 - 3.2):
        b.rect(x - .8, y0 + .3, x + .8, y0 + 1.05, top + .006, GREY)


def hdmi(b, box, pads):
    x0, y0, x1, y1, top = 25.25, -11.3, 39.85, -.1, 6.0
    for p in pads:
        if not p['drill'] and p['pin'] != '0':
            x = middle(p)[0]
            b.box(x - .12, -12.3, 0, x + .12, y0 + .5, .2, GOLD, .02)
    b.box(x0 + .5, y0 - .1, 0, x1 - .5, y0 + 1.5, top - .5, BLACK, .1)
    b.box(x0, y0 + 1.1, 0, x1, y1, top, STEEL, .35)
    for x in (x0 + .9, (x0 + x1) / 2 - 2.6, (x0 + x1) / 2 + 2.6, x1 - .9):
        b.box(x - .75, y0 + .05, top - .45, x + .75, y0 + 1.7, top - .01, STEEL, .12)
    for x in (x0 + 3.9, x1 - 3.9):
        spring(b, x, y0 + 4.0, y1 - 2.0, 1.1, 1.7, top, .32)


def usb_c(b, box, pads):
    x0, y0, x1, y1, top = 2.05, -90.25, 10.95, -83.15, 3.2
    for p in pads:
        if p['plated'] and p['pin'] not in ('0', ''):
            x = middle(p)[0]
            b.box(x - .1, y1 - .3, 0, x + .1, p['box'][3] - .25, .2, GOLD, .02)
    for p in pads:
        if p['drill'] and p['plated']:
            d = p['drill']
            left = middle(p)[0] < 6.5
            b.box(d[0] + .05 if left else x1 - .3, d[1] + .1, 0, x0 + .3 if left else d[2] - .05, d[3] - .1, .35, TIN, .08)
    b.box(x0 + .9, y1 - .2, 0, x1 - .9, y1 + .45, 2.5, BLACK, .1)
    b.box(x0, y0, .05, x1, y1, top, STEEL, 1.25)
    for x in (x0 + 2.3, x1 - 2.3):
        b.rect(x - .38, y0 + 4.3, x + .38, y0 + 4.9, top + .004, GREY, .08)
        b.rect(x - .30, y0 + 4.36, x + .30, y0 + 4.62, top + .008, STEEL)
    b.rect(x0 + 1.5, y1 - .45, x1 - 1.5, y1 - .33, top + .004, GREY)


def card(b, box, pads):
    """The microSD socket: a sheet of steel over the contacts."""
    x0, y0, x1, y1, top = .2, -78.3, 14.25, -62.7, 1.8
    for p in pads:
        if p['drill'] or p['pin'] in ('0', ''):
            continue
        x, y = middle(p)
        if p['box'][0] > 13.5 and p['box'][3] - p['box'][1] < .9:
            b.box(x1 - .3, y - .26, 0, 15.1, y + .26, .2, GOLD, .03)
    for y, out in ((y0, -1), (y1, 1)):
        for x in (4.37, 13.97):
            if x < 14.5:
                b.box(x - .55, min(y, y + out * .75), 0, x + .5, max(y, y + out * .75), .3, TIN, .05)
    b.prism([(x0, y0), (x1, y0), (x1, y1), (x0 + .9, y1), (x0 + .2, y1 - 3.2), (x0, y1 - 4.2)], .2, top, STEEL, .12)
    width = y1 - y0
    for y in (y0 + width * .34, y0 + width * .80):
        # Two springs press the card on its contacts.
        slot = [(7.0, y - .62), (10.1, y - .42), (10.1, y + .42), (7.0, y + .62)]
        b.flat(slot, top + .004, DARK)
        b.flat([(6.98, y - .40), (9.8, y - .22), (9.8, y + .22), (6.98, y + .40)], top + .010, STEEL)
        b.flat([(9.0, y - .27), (9.8, y - .22), (9.8, y + .22), (9.0, y + .27)], top + .016, GOLD)
    b.flat([(2.0, y0 + .55), (5.4, y0 + .55), (5.4, y0 + 2.2), (4.6, y0 + 2.2), (4.0, y0 + 1.45), (2.0, y0 + 1.45)],
           top + .004, DARK)
    b.flat([(2.3, y0 + .75), (5.0, y0 + .75), (5.0, y0 + 1.9), (4.75, y0 + 1.9), (4.2, y0 + 1.2), (2.3, y0 + 1.2)],
           top + .010, STEEL)
    b.rect(x1 - .75, y0 + .9, x1 - .62, y1 - .9, top + .004, GREY)


def battery(b, box, pads):
    """The two and four pin plugs at the edge."""
    x0, y0, _, x1, y1, top = box
    out = x0 > 30
    flip = (lambda x: x) if out else (lambda x: x0 + x1 - x)
    def block(a0, b0, z0, a1, b1, z1, look, bevel=.05):
        p, q = sorted((flip(a0), flip(a1)))
        b.box(p, b0, z0, q, b1, z1, look, bevel)
    def mark(a0, b0, a1, b1, z, look):
        p, q = sorted((flip(a0), flip(a1)))
        b.rect(p, b0, q, b1, z, look)
    for p in pads:
        if p['pin'] not in ('0', ''):
            y = middle(p)[1]
            block(x0, y - .25, 0, x0 + 2.2, y + .25, .5, TIN, .06)
            block(x0 + 1.2, y - .25, 0, x0 + 1.7, y + .25, 2.5, TIN, .06)
    w0, w1 = y0 + .15, y1 - .15
    block(x0 + 1.55, w0, 0, x1, w1, 5.2, DARK_BEIGE, .08)
    block(x0 + 1.55, w0, 0, x0 + 2.45, w1, top, BEIGE, .14)
    block(x0 + 1.9, w0, 0, x1, w0 + .8, top, BEIGE, .14)
    block(x0 + 1.9, w1 - .8, 0, x1, w1, top, BEIGE, .14)
    block(x0 + 2.0, w0 + 1.55, 4.5, x1 - .55, w1 - 1.55, top - .05, BEIGE, .16)
    for y in (w0 + .40, w1 - .40):
        mark(x0 + 3.0, y - .14, x1 - 1.2, y + .14, top + .004, TIN)
    mark(x0 + 2.9, w0 + 1.9, x1 - 1.1, w1 - 1.9, top - .046, ((.58, .43, .24), .55, 0))


def ribbon(b, box, pads):
    """The camera's and the screen's flat cable sockets."""
    x0, y0, _, x1, y1, top = box
    for p in pads:
        if p['pin'] in ('0', '') or p['box'][3] - p['box'][1] > .9:
            continue
        x, y = middle(p)
        if x < (x0 + x1) / 2:
            b.box(x0 - .15, y - .17, 0, x0 + 1.2, y + .17, .3, GOLD, .03)
        else:
            b.box(x1 - 1.6, y - .17, 0, x1 + .1, y + .17, .3, GOLD, .03)
    c = .9
    b.prism([(x0 + .55, y0 + .3), (x1 - 1.5, y0 + .3), (x1 - .8, y0 + .3 + c), (x1 - .8, y1 - .3 - c),
             (x1 - 1.5, y1 - .3), (x0 + .55, y1 - .3)], 0, top - .6, CREAM, .12)
    b.rect(x0 + 1.15, y0 + 3.0, x0 + 1.95, y1 - 3.0, top - .59, DARK)
    for i in range(15):
        y = (y0 + y1) / 2 + i - 7
        b.rect(x0 + 1.2, y - .14, x0 + 1.55, y + .14, top - .586, TIN)
    b.prism([(x0 + 1.9, y0 + 2.5), (x1 - 1.1, y0 + 2.5), (x1 - .35, y0 + 3.6), (x1 - .35, y1 - 3.6),
             (x1 - 1.1, y1 - 2.5), (x0 + 1.9, y1 - 2.5)], top - 2, top, LIGHT_CREAM, .18)
    for y in (y0 + 1.25, y1 - 1.25):
        b.rect(x0 + 1.2, y - .45, x1 - 1.9, y + .45, top - .59, ((.48, .45, .38), .55, 0))


def plug_wall(b, box, pads):
    """UEXT: ten pins in a walled socket, with the notch for the plug's key."""
    x0, y0, x1, y1, top, wall, floor = 49.0, -36.05, 57.65, -16.0, 9.2, 1.15, 2.4
    for p in pads:
        if p['pin'] in ('', '0') or p['drill']:
            continue
        x, y = middle(p)
        low = x < (x0 + x1) / 2
        b.box(p['box'][0] + .25 if low else x1 - .3, y - .3, 0, x0 + .3 if low else p['box'][2] - .25, y + .3, .4, GOLD, .06)
    m = (y0 + y1) / 2
    b.box(x0 + .1, y0 + .1, .3, x1 - .1, y1 - .1, floor, BLACK, 0)
    b.box(x1 - wall, y0, .3, x1, y1, top, BLACK, .14)
    b.box(x0, y0, .3, x1, y0 + wall, top, BLACK, .14)
    b.box(x0, y1 - wall, .3, x1, y1, top, BLACK, .14)
    b.box(x0, y0, .3, x0 + wall, m - 2.3, top, BLACK, .14)
    b.box(x0, m + 2.3, .3, x0 + wall, y1, top, BLACK, .14)
    b.box(x0, m - 2.5, .3, x0 + wall, m + 2.5, 4.2, BLACK, .1)
    for i in range(5):
        for x in (52.05, 54.59):
            y = m + (i - 2) * 2.54
            b.box(x - .32, y - .32, floor - .2, x + .32, y + .32, 8.4, GOLD, .14)


def headset(b, box, pads):
    x0, y0, x1, y1, top = 50.5, -14.0, 56.5, -2.5, 5.0
    for p in pads:
        if p['drill'] or p['pin'] in ('', '0'):
            continue
        x, y = middle(p)
        low = x < (x0 + x1) / 2
        b.box(p['box'][0] + .9 if low else x1 - .3, y - .5, 0, x0 + .3 if low else p['box'][2] - .9, y + .5, .3, GOLD, .05)
    x, z = (x0 + x1) / 2, 2.5
    b.rod(x, y1 - .5, -.25, z, 2.35, BLACK)
    b.rod(x, -.6, -.1, z, 2.45, ((.05, .05, .055), .35, 0))
    b.box(x0, y0, 0, x1, y1, top, BLACK, .2)
    look = ((.045, .045, .05), .5, 0)
    b.rect(x0 + .55, y1 - 1.0, x1 - .55, y1 - .85, top + .004, look)
    b.rect(x0 + .55, y0 + .85, x1 - .55, y0 + 1.0, top + .004, look)
    for p in pads:
        if not p['drill'] and p['pin'] not in ('', '0') and middle(p)[0] > x:
            y = middle(p)[1]
            b.rect(x1 - 1.35, y - .65, x1 - .25, y + .65, top + .004, DARK)
            b.rect(x1 - 1.15, y - .45, x1 - .45, y + .45, top + .008, look)


def through_pins(b, pads, pegs):
    """What a part on the front shows on the back: its pins in their holes."""
    b.back = True
    for p in pads:
        if not p['drill']:
            continue
        x0, y0, x1, y1 = p['drill']
        x, y, w, h = (x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0
        if not p['plated']:
            if pegs and w > 2:
                b.disc(x, y, w * .46, -.5, 1.2, BLACK, .3)
                for a, c in ((w * .30, .12), (.12, w * .30)):
                    b.rect(x - a, y - c, x + a, y + c, 1.204, GREY)
            continue
        if w > 2 or h > 2:
            a, c = (w * .22, h * .34) if h >= w else (w * .34, h * .22)
            b.box(x - a, y - c, -.5, x + a, y + c, .9, TIN, .12)
        else:
            r = min(w, h) * .30
            b.box(x - max(r, w * .5 - .32), y - max(r, h * .5 - .32), -.5, x + max(r, w * .5 - .32),
                  y + max(r, h * .5 - .32), .9, TIN, .1)


CHIPS = {'SOT-23': (.55, False), 'SOT-23-5': (.45, False), 'SOT-23-6': (.45, True), 'SO-8_150mil': (.34, True),
         'SO-8_208mil': (1.32, True), 'SSOP-28': (1.15, True)}
OWN = {'LAN1': network, 'HDMI1': hdmi, 'USB-Serial/JTAG1': usb_c, 'MICRO_SD1': card, 'BAT1': battery,
       'POE_PWR1': battery, 'MIPI-CSI1': ribbon, 'MIPI-DSI1': ribbon, 'UEXT1': plug_wall, 'HEADSETS1': headset,
       'C117': can, 'BOOT1': button, 'RST1': button, 'USB_HOST1-2': usb_a, 'USB_HOST3-4': usb_a}


def build(b, part, box, pads):
    """One part. `box`: x0, y0, z0, x1, y1, z1 as it stands on the board."""
    b.ref, b.back = part['ref'], part['back']
    if part['back']:
        box = [box[0], box[1], -BOARD - box[5], box[3], box[4], -BOARD - box[2]]
    box[2] = max(box[2], 0)
    kind = part['shape']
    numbered = [p for p in pads if p['pin'] not in ('', '0')]
    once = list({(p['pin'], round(middle(p)[0] * 2), round(middle(p)[1] * 2)): p for p in numbered}.values())
    width, height = box[3] - box[0], box[4] - box[1]
    if part['ref'] in OWN:
        OWN[part['ref']](b, box, pads)
        through_pins(b, pads, part['ref'] == 'LAN1')
    elif kind.startswith('R_Array'):
        resistor_row(b, box, once)
    elif kind.startswith(('R_', 'C_')):
        long = max(width, height)
        two_ended(b, box, pads, RESISTOR if kind[0] == 'R' else BROWN, max(box[5], .3), long * (.22 if long < 1.3 else .2))
    elif kind.startswith('L_'):
        two_ended(b, box, pads, GREY, max(box[5], .3), max(width, height) * .2)
    elif kind.startswith('L-CD43'):
        power_coil(b, box, pads)
    elif kind.startswith('LED'):
        light(b, box, pads, kind[9])
    elif kind.startswith(('Crystal', 'Q32')):
        crystal(b, box, pads)
    elif kind.startswith(('DO-214', 'SOD')):
        diode(b, box, pads)
    elif kind.startswith('QFN'):
        no_legs(b, box, pads)
    elif kind.startswith('SOT-223'):
        legged(b, box, once, 1.75, False, wide=('2', .75))
        b.leg((box[0], (box[1] + box[4]) / 2), (1, 0), 1.9, 3.0, .75)
    elif kind.startswith('SOT-563'):
        legged(b, box, once, .2, False)
    else:
        for prefix in sorted(CHIPS, key=len, reverse=True):
            if kind.startswith(prefix):
                inset, dot = CHIPS[prefix]
                legged(b, box, once, inset, dot)
                return
        b.box(box[0], box[1], 0, box[3], box[4], max(box[5], .3), CHIP)
        print('a plain box for', part['ref'], kind)
