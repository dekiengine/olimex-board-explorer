#pragma once

#include "Geometry.h"
#include "map/MapPalette.h"
#include "map/MapPicture.h"
#include "map/MapView.h"
#include "map/WirePainter.h"
#include "map/WirePaths.h"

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
    // Where the light starts.
    WireSource source;
    std::span<const uint16_t> nets;
    // Tracks of the ground to show with them, in its own colour.
    std::span<const uint16_t> groundTracks;
    // The other side's wires too, seen through the board.
    bool isThrough = true;
};

/// The light in the wires: it runs along them from where it starts, and parts
/// where they do. It paints for a part of each frame only, so that the map
/// keeps moving.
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

    /// Where light is running along a wire now.
    struct Head
    {
        // On the map, in millimetres.
        Point place;
        // 0xRRGGBB.
        uint32_t colour;
    };

    WireLight(MapPictures& pictures, MapPalette& palette)
        : m_Pictures(pictures),
          m_Palette(palette)
    {
    }

    /// Lights wires. Those in `goal`, which is where the map goes, come first.
    void Start(const WireChoice& choice, const MapView& goal);
    void Stop();
    bool IsOff() const { return m_Tracks.empty(); }

    /// Each frame. True when what is on the screen changed.
    bool Animate(const MapView& view, const Sizes& sizes, float seconds);

    /// The heads in view, and how much of them shows: they fade at the end.
    std::span<const Head> Heads() const { return m_Heads; }
    float HeadsShown() const;

private:
    struct LitTrack
    {
        // Of kBoardTracks.
        uint16_t track;
        // One of the ground beside the wires.
        bool isGround;
        WireEntry entry;
        // When it is lit from end to end.
        float end;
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
    void Add(uint16_t track, const WireEntry& entry, bool isGround, const MapView& goal, std::vector<LitTrack>& beside);
    /// Lets the light run on.
    void Run(float seconds);
    void FindHeads(const MapPicture& picture, const MapView& view);
    /// True once `picture` has every wire.
    bool PaintSome(MapPicture& picture, const MapView& view, uint64_t until);
    /// Paints the wires in view as far as the light has come. False when
    /// `until` came first.
    bool PaintRun(MapPicture& picture, const MapView& view, uint64_t until);
    /// Paints what of a track the light ran through since `picture` was painted.
    bool PaintNew(MapPicture& picture, const MapView& view, const LitTrack& lit);
    bool PaintTrack(MapPicture& picture, const MapView& view, const LitTrack& lit, Stretch stretch);

    MapPictures& m_Pictures;
    MapPalette& m_Palette;
    // In the order the light comes to them: first those in view.
    std::vector<LitTrack> m_Tracks;
    size_t m_InView = 0;
    std::vector<Head> m_Heads;
    // How far along the wires the light has come, and has to go, in
    // millimetres, and for how long it has run.
    float m_Reach = 0.0f;
    float m_Farthest = 0.0f;
    float m_Seconds = 0.0f;
    bool m_Runs = false;
    // The colours under the wires' edges are still those of the light before.
    bool m_EdgesAreOld = false;
    // The light just changed: nothing is painted in the frame that also draws
    // the panel anew.
    bool m_Rests = false;
    bool m_Changed = false;
};
