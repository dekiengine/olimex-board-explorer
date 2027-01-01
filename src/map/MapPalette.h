#pragma once

#include "map/MapView.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

// What a pixel's byte means. First the picture's own colours. Then a lit
// wire's: how much of the pixel it covers (kLevels, the last all of it), for
// each of a few backdrops, which is how bright what lies under it is. Near
// wires are on the side looked at, far ones are seen through the board, and a
// near one's edge may lie over a far one. Last the ground beside them, in
// fewer steps.
constexpr int kPictureColours = 192;
constexpr int kLevels = 7;
constexpr int kBackdrops = 4;
constexpr int kNearWire = kPictureColours;
constexpr int kOverFarWire = kBackdrops;
constexpr int kFarWire = kNearWire + (kBackdrops + 1) * kLevels;
constexpr int kFarBackdrops = kBackdrops - 1;
constexpr int kGroundWire = kFarWire + kFarBackdrops * kLevels;
constexpr int kGroundLevels = 4;
constexpr int kGroundBackdrops = 2;
static_assert(kGroundWire + kGroundBackdrops * kGroundLevels <= 256);

// The copper's pictures: below this a pixel says what each layer has there,
// from here on that there is no board (tools/map.py).
constexpr int kOutsideCopper = 144;
/// Whether a pixel of them is where the ground fills one of the layers that show.
bool IsGroundFill(uint8_t pixel, bool showsTop, bool showsGround, bool showsBottom);

/// How the map is shown: everything its colours depend on but the wires.
struct MapLook
{
    Side side = Side::Front;
    // 1 all of it, 0 only the background.
    float seen = 1.0f;
    // How dark all that is not lit is, 0 to 1.
    float dark = 0.0f;
    LayerShares layers = { 1.0f, 1.0f, 1.0f, 1.0f };

    bool operator==(const MapLook&) const = default;
};

/// The map's colours. Going dark, peeling the copper and turning the board
/// over only change these, never the pictures.
class MapPalette
{
public:
    using Colours = std::array<uint32_t, 256>;

    /// The front's or the back's own colours, to be filled from its file.
    std::span<uint32_t> OwnColours(Side side) { return m_Own[static_cast<size_t>(side)]; }

    /// Makes the colours anew when they are not already those of `look`.
    void Update(const MapLook& look);
    /// 0xBBGGRR for each byte of a picture.
    const uint32_t* Dimmed() const { return m_Dimmed.data(); }
    /// The same for what stays bright.
    const uint32_t* Bright() const { return m_Bright.data(); }

    /// The ground is what is lit: wires are in its colour.
    void SetGroundAlone(bool isAlone) { m_IsGroundAlone = isAlone; }

    /// The bright end of light that runs, 0xRRGGBB: on the side looked at, seen
    /// through the board, or along the ground.
    uint32_t HeadColour(bool isNear, bool isGround) const;

    /// Before painting: finds how bright each of the picture's colours is.
    void RateColours(Side side);
    /// The backdrop a wire over this colour of the picture is mixed for, 0 to
    /// kBackdrops - 1, and the same for the ground.
    int BackdropOf(uint8_t colour) const { return m_BackdropOf[colour]; }
    int GroundBackdropOf(uint8_t colour) const { return m_BackdropOf[colour] >= kBackdrops / 2 ? 1 : 0; }

    /// Counts a pixel of the picture under a wire's edge: the edges are mixed
    /// with the average of them.
    void CountEdge(int backdrop, uint8_t colour) { ++m_Edges[static_cast<size_t>(backdrop)][colour]; }
    void CountGroundEdge(int backdrop, uint8_t colour) { CountEdge(kBackdrops + backdrop, colour); }
    /// More edges were counted, so Update has work to do.
    void EdgesChanged() { m_EdgesChanged = true; }
    void ForgetEdges() { m_Edges = {}; }

private:
    void ColourCopper(const MapLook& look);
    void ColourSide(const MapLook& look);
    void ColourWires(Colours& colours) const;

    // The front's and the back's.
    std::array<std::array<uint32_t, kPictureColours>, 2> m_Own = {};
    Colours m_Dimmed = {};
    Colours m_Bright = {};
    // What they were last made for.
    std::optional<MapLook> m_Look;
    std::array<uint8_t, kPictureColours> m_BackdropOf = {};
    // How often each colour is under a wire's edge, by backdrop. The last are
    // the ground's.
    std::array<std::array<uint32_t, kPictureColours>, kBackdrops + kGroundBackdrops> m_Edges = {};
    bool m_EdgesChanged = false;
    bool m_IsGroundAlone = false;
};
