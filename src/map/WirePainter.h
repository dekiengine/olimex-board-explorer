#pragma once

#include "data/BoardData.h"
#include "map/MapPalette.h"
#include "map/MapPicture.h"
#include "map/MapView.h"

/// Paints a track into a picture, smooth at its edges. `isGround`: as the
/// ground beside the wires, in its own colour. False when there was no memory
/// for it; painting it again then goes on from there.
bool PaintWire(MapPicture& picture, MapPalette& palette, const MapView& view, const BoardTrack& track, bool isGround);
