#pragma once

#include "Geometry.h"
#include "map/MapPalette.h"
#include "map/MapPicture.h"
#include "map/MapView.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

/// A side's pictures, one for each size.
using MapPictures = std::array<std::array<MapPicture, kMapSizes>, kSides>;

/// What to light.
struct WireChoice
{
    std::span<const uint16_t> nets;
    // Tracks of the ground to show with them, in its own colour.
    std::span<const uint16_t> groundTracks;
    // The other side's wires too, seen through the board.
    bool isThrough = true;
};

/// The light in the wires: what is lit, and how far it has spread. It paints
/// for a part of each frame only, so that the map keeps moving.
class WireLight
{
public:
    /// The sizes of picture it works on.
    struct Sizes
    {
        // The one on the screen, the one that fits how near the map is, and
        // the one that fits where it goes.
        int shown;
        int wanted;
        int goal;
    };

    WireLight(MapPictures& pictures, MapPalette& palette)
        : m_Pictures(pictures),
          m_Palette(palette)
    {
    }

    /// Where the next light starts: it spreads from `place`, at first `radius`
    /// wide.
    void SpreadFrom(Point place, float radius);
    /// Lights wires. Those in `goal`, which is where the map goes, come first.
    void Start(const WireChoice& choice, const MapView& goal);
    void Stop();
    bool IsOff() const { return m_Tracks.empty(); }

    /// Each frame. True when what is on the screen changed.
    bool Animate(const MapView& view, const Sizes& sizes, float seconds);

private:
    struct LitTrack
    {
        // Of kBoardTracks.
        uint16_t track;
        // How near it comes to where the light starts, in hundredths of a millimetre.
        uint16_t distance;
        // One of the ground beside the wires.
        bool isGround;
    };

    MapPicture& PictureOf(Side side, int size)
    {
        return m_Pictures[static_cast<size_t>(side)][static_cast<size_t>(size)];
    }
    /// Takes old light out of the pictures that are needed now. True once
    /// they have none.
    bool EraseNeeded(const MapView& view, const Sizes& sizes, uint64_t until);
    /// Takes it out of the others, a little each frame.
    void EraseHidden(const MapView& view);
    /// Goes on spreading in the picture that shows.
    void Spread(const MapPicture& picture, const MapView& view, float seconds);
    /// How far from where the light starts every wire in view is painted, in millimetres.
    float PaintedTo(const MapPicture& picture) const;
    /// How far the light has come in a picture: not past what is painted.
    uint16_t ReachIn(const MapPicture& picture) const;
    /// True once `picture` has every wire.
    bool PaintSome(MapPicture& picture, const MapView& view, uint64_t until);
    void PaintUpTo(size_t end, MapPicture& picture, const MapView& view, uint64_t until);
    bool PaintTrack(MapPicture& picture, const MapView& view, const LitTrack& lit);

    MapPictures& m_Pictures;
    MapPalette& m_Palette;
    // In the order the light comes to them: first those in view.
    std::vector<LitTrack> m_Tracks;
    size_t m_InView = 0;
    // Where it starts, and how far it has come, in millimetres.
    Point m_From = kMapMiddle;
    float m_FromRadius = 0.0f;
    float m_Reach = 0.0f;
    bool m_Spreads = false;
    // The colours under the wires' edges are still those of the light before.
    bool m_EdgesAreOld = false;
    // The light just changed: nothing is painted in the frame that also draws
    // the panel anew.
    bool m_Rests = false;
    bool m_Changed = false;
};
