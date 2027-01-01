# Tools

They make the files that are not written by hand. None is needed to build the
explorer: what they make is in the project.

Needs Python 3.10 or newer, and [Blender](https://www.blender.org) for the
pictures. Run from the project's folder:

```
git clone https://github.com/OLIMEX/ESP32-P4-PC generated/olimex
git -C generated/olimex checkout 5b532975105126e3f67e636d8075a2454e61ffc3
pip install -r tools/requirements.txt

python tools/board.py
blender -b -P tools/render.py -- top bottom
python tools/map.py
python tools/nets.py
python tools/explorer.py
python tools/pointer.py
```

| File | What |
| --- | --- |
| `board.py` | Reads Olimex's KiCad file and Gerbers, and draws the bare board |
| `render.py` | The board with its parts, seen from above, in Blender |
| `shapes.py` | The shape of each part |
| `map.py` | The map's pictures, from the render and from the copper |
| `nets.py` | The wires and what each part is joined to, `src/data/BoardWires.cpp` |
| `names.py` | What the main parts are called and what they do |
| `parts.json` | How large each fitted part is, and where: `area` is what a click hits, `body` is the part itself (left, bottom, lowest, right, top, highest, in millimetres) |
| `explorer.py` | The scene |
| `pointer.py` | The mouse pointer |
