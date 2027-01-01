#pragma once

#include "Geometry.h"
#include "Layout.h"
#include "Selection.h"
#include "map/MapView.h"

#include <array>
#include <string>
#include <vector>

// Where the panel and the buttons are in the small layouts, in points. The wide
// one is the scene's own.

constexpr int kTopicRows = 9;
constexpr int kPanelItems = 6;

/// What is there whatever is chosen.
struct CompactPanel
{
    // Beside the map, or over the panel under it: a line between the two.
    Box edge;
    Box brand;
    Box hint;
    std::array<Box, kTopicRows> topics;
    Box foot;
    // There is room for it.
    bool hasFoot = false;

    Box back;
    Box mark;
    Box title;

    std::array<Box, kSides> sides;
    std::array<Box, kCopperLayers> layers;
    Box farther;
    Box zoomText;
    Box nearer;
};

/// What is said about a selection, and the parts to go on to.
struct CompactDetail
{
    // Without the empty lines.
    std::string said;
    Box text;
    // Only those there is room for.
    std::vector<Box> items;
    // Their notes fit too.
    bool hasNotes = false;
    Box facts;
    bool hasFacts = false;
};

constexpr int kCompactTextSize = 15;

CompactPanel CompactPanelFor(const Layout& layout);
CompactDetail CompactDetailFor(const Layout& layout, const Selection& selection);
