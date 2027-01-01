# Olimex ESP32-P4-PC explorer

A map of the [Olimex ESP32-P4-PC](https://www.olimex.com/Products/IoT/ESP32-P4/ESP32-P4-PC/open-source-hardware),
drawn by the board itself on its HDMI port. Click a part and its real copper
lights up, with what it is joined to. Made with
[Deki Engine](https://dekiengine.com).

![The explorer, with the processor and its wires lit](docs/explorer.png)

![The whole board](docs/board.png)

## What it does

- **Every part has its name**, what it does, and the parts its wires go to.
- **Every wire is the real one**, read from Olimex's own design files: 273
  parts, 223 nets and more than 7,000 tracks and pads.
- **Topics** such as the picture, the sound or the power, each with the parts
  that take part in it.
- **The four copper layers**, one by one or all together.
- **Runs by itself** when left alone for 45 seconds.
- **1280 x 720 in 24-bit colour.** The map slides at 60 frames a second,
  with fewer while many wires light up.

It needs a screen on the HDMI port. A USB mouse or keyboard is optional.

| Key | What |
| --- | --- |
| Drag, arrow keys | Move |
| Wheel, `+` `-` | Zoom |
| Click | A part or a wire |
| `1` to `9`, `Space` | A topic, the next one |
| `T` `B` `C` | Top, bottom, copper |
| `Esc` | The whole board |

## Build it

You need the [Deki Editor](https://dekiengine.com), version 0.72 or newer, and
the board on a USB-C data cable. A cable that gives it enough power matters once
a keyboard is plugged in.

1. Open this folder in the Deki Editor. It fetches the engine packages.
2. Open **Build → Build Panel** and choose **Olimex ESP32-P4-PC**.
3. Choose the board under **Deploy To** and press **Build & Flash**.

To try it without a board, press Play in the editor, or
[open it in a browser](https://dekiengine.com/play/olimex/). The **Web** platform
builds that one. It fills the window it is in: on a phone the panel goes under the
map, or beside it when the phone is turned, and two fingers zoom.

The map shows revision D of the board. The program runs on revision C too. Deki's
support for the board is experimental, and a revision C can freeze now and then;
the reset button starts it again.

## What is where

| Folder | What |
| --- | --- |
| `src/` | `Explorer` is the mouse, the keys and what follows from them. `Selection` is what is lit and said. `BoardMap` is the map as a component of the scene. `Layout` is how the screen is shared, on a monitor and on a phone |
| `src/map/` | Draws the board: where things are, how the map moves, its pixels and colours, the light in the wires |
| `src/ui/` | The panel, and the names on the map |
| `src/data/` | The board's parts and wires, and the text of the topics |
| `assets/` | The scene, the pictures and the font |
| `tools/` | Python scripts that make the scene, the pictures and the wires: see [tools/README.md](tools/README.md) |
| `tests/` | Tests that need no board and no screen |
| `platforms/` | Settings for the board and for the PC |

Every pixel of the board is a number that stands for a colour. Going dark,
lighting a wire and peeling the copper change the colours, not the pixels. That
is what keeps it quick.

## Licence

The code is Apache 2.0, see [LICENSE](LICENSE). The board's wires and pictures
are made from Olimex's open hardware design and stay under its licence, the
CERN Open Hardware Licence v2, Strongly Reciprocal. So does the project taken
as a whole. Which file is under what, and who made what, is in
[CREDITS.md](CREDITS.md).

This is not an Olimex product. Olimex and its logo belong to Olimex Ltd.
