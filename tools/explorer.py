"""Makes the explorer's scene, assets/scenes/main.scene: the map, the panel
beside it and the buttons on it.

Places and sizes are in pixels, places from the screen's top left corner to
the middle of a thing. src/ui finds the objects by their names.

SHOW in the environment says what to show at the start: a topic's name, a
part's, or 'copper'.
"""
import json
import os
from pathlib import Path

PROJECT = Path(__file__).resolve().parent.parent
SCENE = PROJECT / 'assets/scenes/main.scene'

# The same as in src/Screen.h.
SCREEN_WIDTH, SCREEN_HEIGHT = 1280, 720
PIXELS_PER_METER = 16.0
MIDDLE = (SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2)

# The map fills the screen up to here, the panel has the rest.
MAP_WIDTH = 860
PANEL_LEFT, PANEL_RIGHT = 884, 1256
PANEL_WIDTH = PANEL_RIGHT - PANEL_LEFT
PANEL_MIDDLE = (PANEL_LEFT + PANEL_RIGHT) / 2

# The same as in src/ui: kRows, kItems and kCount.
ROWS, ITEMS, LABELS = 9, 6, 6

FONT = '7cda8d97-3f08-ad42-f7d6-c33f32324c4d'
POINTER = '0c5b1d52-93f1-4b0e-8a37-6d1f2e9c4a85'

WHITE = '#FFFFFFFF'
SOFT = '#96A8C6FF'
ACCENT = '#5CE1FFFF'
BODY = '#D3DDEEFF'
BUTTON = '#182640FF'
KEYCAP = '#0F1930FF'
KEYCAP_TEXT = '#7F93B8FF'
BACKGROUND = '#0D1424FF'
PANEL = '#101A2EFF'
PANEL_EDGE = '#22314EFF'
LABEL = '#2A3F6CF8'
TIP = '#22406CF8'

SIDES = ['Top', 'Bottom', 'Copper']
LAYERS = [('Top', '#EC544EFF'), ('Power', '#F0B446FF'), ('Ground', '#46BE82FF'), ('Bottom', '#548CF0FF')]


# ---------------------------------------------------------------------------
# Objects and components
# ---------------------------------------------------------------------------

def thing(name, *components, at=MIDDLE, children=(), active=True):
    """An object of the scene, placed on the screen: see to_scene."""
    return {'name': name, 'components': components, 'at': at, 'children': children, 'active': active}


def to_scene(item, ids, parent_at=MIDDLE):
    """The object as the scene file has it, placed from its parent."""
    children = [to_scene(child, ids, item['at']) for child in item['children']]
    (x, y), (parent_x, parent_y) = item['at'], parent_at
    return {
        'active': item['active'],
        'id': next(ids),
        'name': item['name'],
        'children': children,
        'components': [{'type': kind, 'properties': properties} for kind, properties in item['components']],
        'transform': {
            'rotation': 0.0,
            'scaleX': 1.0,
            'scaleY': 1.0,
            'x': (x - parent_x) / PIXELS_PER_METER,
            'y': (parent_y - y) / PIXELS_PER_METER,
        },
    }


def text(words, size, width, height, color=WHITE, align='Left', vertical='Middle', order=20):
    return ('Deki2D::TextComponent', {
        'text': words,
        'font': {'guid': '', 'source': FONT},
        'fontSize': size,
        'width': width / PIXELS_PER_METER,
        'height': height / PIXELS_PER_METER,
        'color': color,
        'align': align,
        'verticalAlign': vertical,
        'sortingOrder': order,
    })


def box(width, height, color, radius=0, order=10):
    return ('Deki2D::ShapeComponent', {
        'kind': 'Rectangle',
        'width': width / PIXELS_PER_METER,
        'height': height / PIXELS_PER_METER,
        'color': color,
        'cornerRadius': radius / PIXELS_PER_METER,
        'sortingOrder': order,
    })


def arrow_left(width, height, color, order):
    return ('Deki2D::ShapeComponent', {
        'kind': 'Triangle',
        'direction': 'Left',
        'width': width / PIXELS_PER_METER,
        'height': height / PIXELS_PER_METER,
        'color': color,
        'sortingOrder': order,
    })


def sprite(guid, order):
    return ('Deki2D::SpriteComponent', {'sprite': {'guid': guid, 'source': guid}, 'sortingOrder': order})


def map_picture(side):
    guid = json.loads((PROJECT / f'assets/textures/map_{side}.png.data').read_text())['guid']
    return {'guid': guid, 'source': guid}


# ---------------------------------------------------------------------------
# What the panel and the map are made of
# ---------------------------------------------------------------------------

def button(name, left, top, width, height, words=' ', size=17, align='Center', padding=0, radius=10, order=12,
           extras=lambda x, y: ()):
    """A rounded box with a text on it. `extras` makes what else is on it, from its middle."""
    x, y = at = (left + width / 2, top + height / 2)
    return thing(name, at=at, children=[
        thing(name + 'Back', box(width, height, BUTTON, radius, order), at=at),
        thing(name + 'Text', text(words, size, width - 2 * padding, height, align=align, order=order + 2), at=at),
        *extras(x, y),
    ])


def keycap(name, width, height, back, key, color, at):
    """A key of the keyboard, as a hint."""
    return [
        thing(name + 'Back', box(width, height, back, 7, 13), at=at),
        thing(name + 'Text', text(key, 14, width, height, color, 'Center'), at=at),
    ]


def label(name, color, order):
    return thing(name, active=False, children=[
        thing(name + 'Back', box(80, 26, color, 13, order)),
        thing(name + 'Text', text(' ', 16, 360, 26, align='Center', order=order + 1)),
    ])


def topic_row(index):
    def extras(_, y):
        key_at = (PANEL_RIGHT - 28, y)
        return [
            thing(f'Row{index}Dot', box(12, 12, WHITE, 6, 14), at=(PANEL_LEFT + 26, y)),
            thing(f'Row{index}Key', at=key_at,
                  children=keycap(f'Row{index}Cap', 26, 26, KEYCAP, str(index + 1), KEYCAP_TEXT, key_at)),
        ]
    return button(f'Row{index}', PANEL_LEFT, 148 + index * 53, PANEL_WIDTH, 47, size=21, align='Left', padding=50,
                  extras=extras)


def part_item(index):
    """A part to go on to. src/ui/Panel.cpp puts it under the text."""
    top = 350 + index * 54
    at = (PANEL_MIDDLE, top + 24)
    return thing(f'Item{index}', at=at, children=[
        thing(f'Item{index}Back', box(PANEL_WIDTH, 48, BUTTON, 10, 12), at=at),
        thing(f'Item{index}Text', text(' ', 17, PANEL_WIDTH - 28, 22), at=(PANEL_MIDDLE, top + 14)),
        thing(f'Item{index}Does', text(' ', 14, PANEL_WIDTH - 28, 20, SOFT), at=(PANEL_MIDDLE, top + 34)),
    ])


def key_hints():
    """The keys below the topics, and what they do."""
    y = 669
    keys = [(0, 24, 'T'), (76, 24, 'B'), (178, 24, 'C'), (276, 56, 'Space')]
    words = [(32, 'top'), (108, 'bottom'), (210, 'copper'), (340, 'next')]
    hints = []
    for i, (x, width, key) in enumerate(keys):
        at = (PANEL_LEFT + x + width / 2, y)
        hints.append(thing(f'Cap{i}', at=at, children=keycap(f'Cap{i}', width, 24, BUTTON, key, SOFT, at)))
    for i, (x, word) in enumerate(words):
        hints.append(thing(f'CapText{i}', text(word, 15, 70, 24, KEYCAP_TEXT), at=(PANEL_LEFT + x + 35, y)))
    return hints


def topic_list():
    return thing('List', children=[
        thing('ListHead', text('Pick a topic, or click a part or a wire', 16, PANEL_WIDTH, 24, ACCENT),
              at=(PANEL_MIDDLE, 128)),
        *[topic_row(i) for i in range(ROWS)],
        thing('ListFoot', text('Drag to move.  Wheel to zoom.', 15, PANEL_WIDTH, 24, KEYCAP_TEXT),
              at=(PANEL_MIDDLE, 636)),
        *key_hints(),
    ])


def detail():
    """What is said about what is chosen. It is in the place of the topics."""
    def back_arrow(x, y):
        return [thing('BackArrow', arrow_left(7, 10, SOFT, 14), at=(x - 28, y))]
    return thing('Detail', active=False, children=[
        button('Back', PANEL_LEFT, 112, 92, 32, '   Back', 16, radius=16, extras=back_arrow),
        thing('DetailMark', box(6, 36, WHITE, 3, 12), at=(PANEL_LEFT + 3, 176)),
        thing('DetailTitle', text(' ', 32, PANEL_WIDTH - 20, 44), at=(PANEL_MIDDLE + 10, 176)),
        thing('DetailText', text(' ', 17, PANEL_WIDTH, 160, BODY, vertical='Top'), at=(PANEL_MIDDLE, 284)),
        *[part_item(i) for i in range(ITEMS)],
        thing('DetailFacts', text(' ', 15, PANEL_WIDTH, 44, ACCENT, vertical='Bottom'), at=(PANEL_MIDDLE, 680)),
    ])


def side_buttons():
    return [button(f'Side{i}', 18 + i * 92, 664, 88, 38, side, order=31) for i, side in enumerate(SIDES)]


def layer_buttons():
    """The copper's layers, above the sides while the copper shows."""
    def layer(i, name, color):
        def dot(x, y):
            return [thing(f'Layer{i}Dot', box(10, 10, color, 5, 33), at=(x - 39, y))]
        return button(f'Layer{i}', 18 + i * 112, 618, 106, 34, name, 16, order=31, extras=dot)
    return thing('Layers', active=False, children=[layer(i, *names) for i, names in enumerate(LAYERS)])


def zoom_buttons():
    y = 683

    def minus(x, y):
        return [thing('Minus', box(12, 2, WHITE, 1, 33), at=(x, y))]

    def plus(x, y):
        return [thing('Plus', box(12, 2, WHITE, 1, 33), at=(x, y)),
                thing('Plus2', box(2, 12, WHITE, 1, 33), at=(x, y))]
    return [
        button('Farther', 732, 664, 38, 38, size=22, order=31, extras=minus),
        thing('ZoomBack', box(118, 38, BUTTON, 10, 30), at=(791, y)),
        thing('ZoomText', text('1x', 17, 40, 38, align='Center', order=33), at=(791, y)),
        button('Nearer', 812, 664, 38, 38, size=22, order=31, extras=plus),
    ]


def scene(show_first):
    middle_y = SCREEN_HEIGHT / 2
    return thing('Root', children=[
        thing('Camera', ('DekiRendering::CameraComponent', {
            'clearColor': BACKGROUND,
            'orthoHeight': SCREEN_HEIGHT / PIXELS_PER_METER,
        })),
        thing('Map', ('BoardMap', {
            'frontImage': map_picture('top'),
            'backImage': map_picture('bottom'),
            'copperImage': map_picture('copper'),
            'areaWidth': MAP_WIDTH,
            'areaHeight': SCREEN_HEIGHT,
            'sortingOrder': 0,
        })),
        thing('PanelBack', box(SCREEN_WIDTH - MAP_WIDTH, SCREEN_HEIGHT, PANEL, 0, 8), at=(PANEL_MIDDLE, middle_y)),
        thing('PanelEdge', box(1, SCREEN_HEIGHT, PANEL_EDGE, 0, 9), at=(MAP_WIDTH + 0.5, middle_y)),
        thing('Brand', text('ESP32-P4-PC', 34, PANEL_WIDTH, 44), at=(PANEL_MIDDLE, 50)),
        thing('BrandSub', text('Drawn by the board you are looking at', 17, PANEL_WIDTH, 26, SOFT),
              at=(PANEL_MIDDLE, 84)),
        topic_list(),
        detail(),
        *side_buttons(),
        layer_buttons(),
        *zoom_buttons(),
        *[label(f'Label{i}', LABEL, 24) for i in range(LABELS)],
        label('Tip', TIP, 40),
        # Its tip, which is near its top left corner, is where the pointer is.
        thing('Pointer', active=False,
              children=[thing('PointerArrow', sprite(POINTER, 50), at=(MIDDLE[0] + 8, MIDDLE[1] + 11))]),
        thing('Explorer', ('Explorer', {'idleSeconds': 45.0, 'topicSeconds': 10.0, 'showFirst': show_first})),
    ])


def main():
    ids = iter(range(1, 10000))
    root = to_scene(scene(os.environ.get('SHOW', '')), ids)
    with open(SCENE, 'w', newline='\n') as file:
        json.dump({'formatVersion': 1, 'objects': [root]}, file, indent=2)


if __name__ == '__main__':
    main()
