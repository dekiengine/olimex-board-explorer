#include "Layout.h"

#include "Screen.h"

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

namespace
{
// The panel's width beside the map.
constexpr float kWidePanel = 420.0f;
// On a phone on its side: this share of the screen, between these.
constexpr float kLowShare = 0.45f;
constexpr float kLowPanelLeast = 280.0f;
constexpr float kLowPanelMost = 340.0f;
// Its height under the map: what it has to have, and all it has a use for.
constexpr float kTallPanelLeast = 300.0f;
constexpr float kTallPanelMost = 380.0f;
// What the map needs around the board: above it, and for the buttons below.
constexpr float kAbove = 8.0f;
constexpr float kButtons = 56.0f;
// The small layouts are made for a phone this wide, or this high on its side.
// They are drawn no larger than kLargest times that, and never have less room
// than kLeast.
constexpr float kPhone = 390.0f;
constexpr float kLeast = 356.0f;
constexpr float kLargest = 1.5f;
// A page lower than this has no room for the wide one.
constexpr float kLowBelow = 560.0f;
// The room around the whole board beside the wide panel: at its sides, and
// above it and below, where the buttons are.
constexpr float kWideAcross = 14.0f;
constexpr float kWideDown = 80.0f;

/// The density to draw at, no larger than `density`: text is only drawn sharp
/// at whole and half ones, and at 64ths below 1.
float SharpDensity(float density)
{
    const float steps = density < 1.0f ? 64.0f : 2.0f;
    return std::floor(density * steps + 0.001f) / steps;
}

/// For the small layouts, where `across` is what there is least of.
float SmallDensity(float across, float pagePixels)
{
    const float density = std::min(across / kPhone, kLargest * pagePixels);
    // The nearest one, if that leaves enough room.
    return SharpDensity(std::max(std::min(density + 0.25f, across / kLeast), 0.1f));
}

/// The scene's steps of the zoom, from another scale for the whole board.
std::array<float, kMapSizes> ScalesFrom(float whole)
{
    std::array<float, kMapSizes> scales = kMapScales;
    for (float& scale : scales)
    {
        scale *= whole / kMapScales.front();
    }
    return scales;
}

/// A frame for a small map: the whole board fills it, and the steps of the zoom
/// are from there.
MapFrame SmallMap(float width, float height)
{
    MapFrame map;
    map.width = width;
    map.height = height;
    const float whole = std::min(width / kMapWidth, (height - kAbove - kButtons) / kMapHeight);
    map.scales = { whole, whole * 2.0f, whole * 4.0f };
    map.closest = std::max(whole * 6.0f, kMapScales.back());
    map.boxRoomDown = kButtons + 40.0f;
    map.boxUp = map.wholeUp = (kButtons - kAbove) * 0.5f;
    map.pastDown = kButtons;
    map.isFitted = true;
    return map;
}
}  // namespace

Layout LayoutFor(int width, int height, float pagePixels)
{
    const float across = static_cast<float>(width);
    const float down = static_cast<float>(height);
    Layout layout;
    if (height > width)
    {
        layout.kind = Layout::Kind::Tall;
        layout.density = SmallDensity(across, pagePixels);
    }
    else if (down < kLowBelow * pagePixels)
    {
        layout.kind = Layout::Kind::Low;
        layout.density = SmallDensity(down, pagePixels);
    }
    else
    {
        layout.density = SharpDensity(std::min(across / kScreenWidth, down / kScreenHeight));
    }
    layout.width = across / layout.density;
    layout.height = down / layout.density;

    switch (layout.kind)
    {
        case Layout::Kind::Wide:
            layout.panel = { layout.width - kWidePanel, 0.0f, layout.width, layout.height };
            layout.map.width = layout.panel.left;
            layout.map.height = layout.height;
            // On the scene's screen that is the scene's own scale.
            layout.map.scales = ScalesFrom(
                std::min((layout.map.width - kWideAcross) / kMapWidth, (layout.height - kWideDown) / kMapHeight));
            layout.map.closest = layout.map.scales.back();
            break;
        case Layout::Kind::Low:
            layout.panel = { layout.width -
                                 std::round(std::clamp(layout.width * kLowShare, kLowPanelLeast, kLowPanelMost)),
                             0.0f, layout.width, layout.height };
            layout.map = SmallMap(layout.panel.left, layout.height);
            break;
        case Layout::Kind::Tall:
        {
            const float board = layout.width / kMapWidth * kMapHeight + kAbove + kButtons;
            const float panel = std::clamp(layout.height - board, kTallPanelLeast, kTallPanelMost);
            layout.panel = { 0.0f, layout.height - panel, layout.width, layout.height };
            layout.map = SmallMap(layout.width, layout.panel.top);
            break;
        }
    }
    return layout;
}

float PagePixels()
{
#ifdef __EMSCRIPTEN__
    return static_cast<float>(emscripten_get_device_pixel_ratio());
#else
    return 1.0f;
#endif
}
