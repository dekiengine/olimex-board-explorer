#pragma once

#include "Geometry.h"
#include "data/BoardData.h"

#include <array>
#include <cstdint>

/// What the map shows of the board.
enum class Side : uint8_t
{
    Front,
    Back,
    // The four layers of copper, one over the other.
    Copper,
};
constexpr int kSides = 3;

// The pictures (tools/map.py): the board lying on its side, kMapEdge of room
// around it. Places on the map are in millimetres from their top left corner.
constexpr float kMapEdge = 2.0f;
constexpr float kMapWidth = kBoardHeight + 2.0f * kMapEdge;
constexpr float kMapHeight = kBoardWidth + 2.0f * kMapEdge;
constexpr Point kMapMiddle = { kMapWidth * 0.5f, kMapHeight * 0.5f };

// Pixels a millimetre at each size the pictures are kept in.
constexpr int kMapSizes = 3;
constexpr std::array<float, kMapSizes> kMapScales = { 9.0f, 15.0f, 25.0f };

/// The picture to draw at `scale` pixels a millimetre.
int MapSizeFor(float scale);

/// How much of each layer of copper shows, 0 to 1.
using LayerShares = std::array<float, kCopperLayers>;

/// Which part of the map is on the screen, and what is where on it.
struct MapView
{
    // The place in the middle.
    Point middle = kMapMiddle;
    // Pixels a millimetre.
    float scale = kMapScales[0];
    Side side = Side::Front;
    // The part of the screen it fills, from the left and the top, in pixels.
    float areaWidth = 0.0f;
    float areaHeight = 0.0f;

    /// Where a place on the board is on this side's map, and the other way.
    Point FromBoard(Point board) const;
    Point ToBoard(Point place) const;
    Point ToScreen(Point place) const;
    Point FromScreen(Point screen) const;

    /// What of the map is on the screen.
    Box Area() const;
    Box BoxOf(const BoardPart& part) const;
    /// Whether a part is on this side.
    bool Shows(const BoardPart& part) const;
    /// Whether a track is on this side, and not seen through the board.
    bool Shows(const BoardTrack& track) const;
    /// Whether a track, on any side, is in the area.
    bool Reaches(const BoardTrack& track) const;

    /// The part at a place on the screen, or -1. Where there is none, the
    /// nearest no farther than `reach` pixels: a finger is not exact.
    int PartAt(Point screen, float reach = 0.0f) const;
    /// The wire there, among the nets from `first` on, or -1. In the copper
    /// only the layers that show are looked at.
    int NetAt(Point screen, const LayerShares& layers, int first = 0) const;
};
