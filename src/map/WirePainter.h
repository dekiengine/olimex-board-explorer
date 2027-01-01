#pragma once

#include "data/BoardData.h"
#include "map/MapPalette.h"
#include "map/MapPicture.h"
#include "map/MapView.h"

/// From where to where along a track, in millimetres from its start.
struct Stretch
{
    float from;
    float to;
};

/// Paints a stretch of a track into a picture, smooth at its edges and with
/// round ends. Stretches that meet look like one. `isGround`: as the ground
/// beside the wires, in its own colour. False when there was no memory for it;
/// painting it again then goes on from there.
bool PaintWire(MapPicture& picture, MapPalette& palette, const MapView& view, const BoardTrack& track, Stretch stretch,
               bool isGround);
