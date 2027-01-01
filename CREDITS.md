# Credits

## The board

The ESP32-P4-PC is designed by Olimex Ltd, Bulgaria, and is open hardware:
https://github.com/OLIMEX/ESP32-P4-PC

Its hardware design is licensed under the CERN Open Hardware Licence Version 2,
Strongly Reciprocal (CERN-OHL-S-2.0): see `LICENSES/CERN-OHL-S-2.0.txt`. These
files are made from it and are under the same licence:

- `src/data/BoardWires.cpp`
- `assets/textures/map_top.png`, `map_bottom.png` and `map_copper.png`
- `tools/parts.json`
- `docs/explorer.png` and `docs/board.png`

**What they are made from:** the KiCad file and the Gerbers of revision D, as
they were at commit `5b532975105126e3f67e636d8075a2454e61ffc3` of the repository
above.

**What was changed** (January 2027, DevKirbyrawr): the tracks, pads and nets were
turned into tables for the program, each part was given a name and a
description, and the board was drawn as pictures seen from above. It is a map to
look at. It is not meant for making the board: use Olimex's own files for that.

**Where the source is:** https://github.com/dekiengine/olimex-board-explorer.
The scripts in `tools/` make all of these files again from Olimex's.

They come without any warranty, as that licence says.

Olimex, the Olimex logo and the other marks printed on the board belong to their
owners. They are in the pictures because they are on the board.

## The pictures of the parts

The connectors, chips and other parts on the map were drawn for this project by
DevKirbyrawr with AI assistance. `tools/shapes.py` builds each one from nothing
in Blender (https://www.blender.org). No maker's 3D model is used.

`assets/textures/pointer.png`, the mouse pointer, is drawn by `tools/pointer.py`.

## Fonts

Nunito (SemiBold) ships with the project, by The Nunito Project Authors
(https://github.com/googlefonts/nunito), licensed under the SIL Open Font
License 1.1: see `LICENSES/Nunito-OFL.txt`.

## Code

The explorer was written by DevKirbyrawr with AI assistance, on the Deki engine
(https://github.com/dekiengine). It is licensed under the Apache License 2.0:
see `LICENSE`.

## The project as a whole

The code can be used on its own under the Apache License 2.0. The project with
the board's data in it, and the program built from it, are passed on under
CERN-OHL-S-2.0, as that licence asks. The font keeps its own licence.
