#include "map/MapView.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
// A small part may be missed by this many pixels, and a wire.
constexpr float kPartMargin = 3.0f;
constexpr float kWireMargin = 5.0f;
// A picture may be enlarged this much: that is quicker than making one
// smaller, and only seen while the map zooms.
constexpr float kLargest = 1.45f;

bool IsSeen(Layer layer, Side side, const LayerShares& layers)
{
    if (layer == Layer::Through)
    {
        return true;
    }
    switch (side)
    {
        case Side::Front: return layer == Layer::Top;
        case Side::Back: return layer == Layer::Bottom;
        case Side::Copper: return layers[static_cast<size_t>(layer)] > 0.5f;
    }
    return false;
}
}  // namespace

int MapSizeFor(float scale)
{
    int size = 0;
    while (size < kMapSizes - 1 && scale > kMapScales[static_cast<size_t>(size)] * kLargest)
    {
        ++size;
    }
    return size;
}

Point MapView::FromBoard(Point board) const
{
    // The board lies on its side; its back is turned over like a page.
    return { kMapEdge + (side == Side::Back ? board.y : kBoardHeight - board.y), kMapEdge + board.x };
}

Point MapView::ToBoard(Point place) const
{
    return { place.y - kMapEdge, side == Side::Back ? place.x - kMapEdge : kMapEdge + kBoardHeight - place.x };
}

Point MapView::ToScreen(Point place) const
{
    return { areaWidth * 0.5f + (place.x - middle.x) * scale, areaHeight * 0.5f + (place.y - middle.y) * scale };
}

Point MapView::FromScreen(Point screen) const
{
    return { middle.x + (screen.x - areaWidth * 0.5f) / scale, middle.y + (screen.y - areaHeight * 0.5f) / scale };
}

Box MapView::Area() const
{
    const float halfWidth = areaWidth * 0.5f / scale;
    const float halfHeight = areaHeight * 0.5f / scale;
    return { middle.x - halfWidth, middle.y - halfHeight, middle.x + halfWidth, middle.y + halfHeight };
}

Box MapView::BoxOf(const BoardPart& part) const
{
    const Point a = FromBoard({ part.box.left, part.box.top });
    const Point b = FromBoard({ part.box.right, part.box.bottom });
    return { std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y) };
}

bool MapView::Shows(const BoardPart& part) const
{
    return side == Side::Copper || part.isBack == (side == Side::Back);
}

bool MapView::Shows(const BoardTrack& track) const
{
    constexpr LayerShares kEvery = { 1.0f, 1.0f, 1.0f, 1.0f };
    return IsSeen(track.layer, side, kEvery);
}

bool MapView::Reaches(const BoardTrack& track) const
{
    // A millimetre for how wide it is.
    constexpr float kRoom = 1.0f;
    const Point a = FromBoard(track.Start());
    const Point b = FromBoard(track.End());
    const Box area = Area();
    return std::min(a.x, b.x) < area.right + kRoom && std::max(a.x, b.x) > area.left - kRoom &&
           std::min(a.y, b.y) < area.bottom + kRoom && std::max(a.y, b.y) > area.top - kRoom;
}

int MapView::PartAt(Point screen, float reach) const
{
    // The copper has no parts on it.
    if (side == Side::Copper)
    {
        return -1;
    }
    const Point place = FromScreen(screen);
    int best = -1;
    float smallest = std::numeric_limits<float>::max();
    int near = -1;
    float nearest = reach / scale;
    for (size_t i = 0; i < kBoardParts.size(); ++i)
    {
        const BoardPart& part = kBoardParts[i];
        if (!Shows(part))
        {
            continue;
        }
        const Box box = BoxOf(part);
        const float area = box.Width() * box.Height();
        if (area < smallest && box.Contains(place, kPartMargin / scale))
        {
            smallest = area;
            best = static_cast<int>(i);
        }
        const float away = std::hypot(place.x - std::clamp(place.x, box.left, box.right),
                                      place.y - std::clamp(place.y, box.top, box.bottom));
        if (away < nearest)
        {
            nearest = away;
            near = static_cast<int>(i);
        }
    }
    return best >= 0 ? best : near;
}

int MapView::NetAt(Point screen, const LayerShares& layers, int first) const
{
    const Point board = ToBoard(FromScreen(screen));
    int best = -1;
    float nearest = kWireMargin / scale;
    for (size_t i = static_cast<size_t>(first); i < kBoardNets.size(); ++i)
    {
        for (const BoardTrack& track : kBoardNets[i].tracks)
        {
            if (!IsSeen(track.layer, side, layers))
            {
                continue;
            }
            const float away = track.DistanceTo(board) - track.width * 0.005f;
            if (away < nearest)
            {
                nearest = away;
                best = static_cast<int>(i);
            }
        }
    }
    return best;
}
