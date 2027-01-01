#pragma once

#include "Geometry.h"
#include "map/MapCamera.h"

/// How the map and the panel share the screen. Everything is in points: a point
/// is a pixel on the screen the scene was made for (Screen.h), and about the
/// size of one there on others. Places are from the top left corner.
struct Layout
{
    enum class Kind
    {
        // The panel beside the map, as in the scene.
        Wide,
        // A phone held upright: the panel under the map.
        Tall,
        // A phone on its side: a small panel beside the map.
        Low,
    };

    Kind kind = Kind::Wide;
    float width = 0.0f;
    float height = 0.0f;
    // Pixels of the screen in a point.
    float density = 1.0f;
    Box panel;
    // The map's part of the screen starts at the top left corner.
    MapFrame map;

    bool IsCompact() const { return kind != Kind::Wide; }

    bool operator==(const Layout&) const = default;
};

/// The layout for a screen of `width` by `height` pixels. `pagePixels`: how many
/// of them a browser counts as one, which is about the same size on any phone;
/// 1 where there is no browser.
Layout LayoutFor(int width, int height, float pagePixels);

/// What LayoutFor is to be told here.
float PagePixels();
