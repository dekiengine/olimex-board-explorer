#include "map/MapPalette.h"

#include <algorithm>

namespace
{
struct Colour
{
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};
constexpr Colour kBackground = { 13.0f, 20.0f, 36.0f };
constexpr Colour kHoleColour = { 6.0f, 9.0f, 16.0f };
constexpr Colour kNearLight = { 72.0f, 214.0f, 240.0f };
constexpr Colour kFarLight = { 250.0f, 166.0f, 64.0f };
constexpr Colour kGroundLight = { 104.0f, 205.0f, 124.0f };
// By Layer.
constexpr Colour kCopper[kCopperLayers] = {
    { 206.0f, 92.0f, 84.0f }, { 240.0f, 180.0f, 70.0f }, { 70.0f, 190.0f, 130.0f }, { 84.0f, 140.0f, 240.0f }
};
constexpr int kHole = kOutsideCopper + 1;
// How strongly the top's and the bottom's copper shows: nothing, the area filled with ground, a track's edge, a track.
constexpr float kTrackCover[4] = { 0.0f, 0.14f, 0.55f, 0.95f };
// The power and the ground fill the board: faint under a side's tracks, strong on their own.
constexpr float kPlaneUnder = 0.07f;
constexpr float kPlaneAlone = 0.55f;
// How much of its colour what is not lit loses.
constexpr float kDarkest = 0.74f;

Colour Mix(const Colour& a, const Colour& b, float share)
{
    return { a.r + (b.r - a.r) * share, a.g + (b.g - a.g) * share, a.b + (b.b - a.b) * share };
}

uint32_t Pack(const Colour& c)
{
    const auto byte = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 255.0f) + 0.5f); };
    return byte(c.r) | byte(c.g) << 8 | byte(c.b) << 16;
}

Colour Unpack(uint32_t c)
{
    return { static_cast<float>(c & 255u), static_cast<float>(c >> 8 & 255u), static_cast<float>(c >> 16 & 255u) };
}

/// The average of a palette's colours, each `counts` times.
Colour Average(std::span<const uint32_t> colours, std::span<const uint32_t, kPictureColours> counts)
{
    Colour sum;
    float total = 0.0f;
    for (size_t i = 0; i < counts.size(); ++i)
    {
        if (const float count = static_cast<float>(counts[i]); count > 0.0f)
        {
            const Colour c = Unpack(colours[i]);
            sum = { sum.r + c.r * count, sum.g + c.g * count, sum.b + c.b * count };
            total += count;
        }
    }
    return total > 0.0f ? Colour{ sum.r / total, sum.g / total, sum.b / total } : kBackground;
}

/// A wire's colour over a backdrop, from barely covering a pixel to all of it.
void MixLevels(std::span<uint32_t> to, const Colour& backdrop, const Colour& wire)
{
    for (size_t level = 0; level < to.size(); ++level)
    {
        to[level] = Pack(Mix(backdrop, wire, static_cast<float>(level + 1) / static_cast<float>(to.size())));
    }
}
}  // namespace

bool IsGroundFill(uint8_t pixel, bool showsTop, bool showsGround, bool showsBottom)
{
    return pixel < kOutsideCopper && ((showsTop && (pixel & 3) == 1) || (showsGround && pixel / 16 % 3 != 0) ||
                                      (showsBottom && (pixel >> 2 & 3) == 1));
}

uint32_t MapPalette::HeadColour(bool isNear, bool isGround) const
{
    constexpr Colour kWhite = { 255.0f, 255.0f, 255.0f };
    constexpr float kWhiteness = 0.65f;
    const Colour& wire = isGround || (isNear && m_IsGroundAlone) ? kGroundLight : isNear ? kNearLight : kFarLight;
    const Colour c = Mix(wire, kWhite, kWhiteness);
    return Pack({ c.b, c.g, c.r });
}

void MapPalette::RateColours(Side side)
{
    const uint32_t* const colours = side == Side::Copper ? m_Bright.data() : m_Own[static_cast<size_t>(side)].data();
    for (size_t i = 0; i < m_BackdropOf.size(); ++i)
    {
        const Colour c = Unpack(colours[i]);
        const float light = c.r * 0.3f + c.g * 0.6f + c.b * 0.1f;
        m_BackdropOf[i] = light < 32.0f ? 0 : light < 80.0f ? 1 : light < 150.0f ? 2 : 3;
    }
}

void MapPalette::Update(const MapLook& look)
{
    if (look == m_Look && !m_EdgesChanged)
    {
        return;
    }
    m_Look = look;
    m_EdgesChanged = false;
    if (look.side == Side::Copper)
    {
        ColourCopper(look);
    }
    else
    {
        ColourSide(look);
    }
    for (Colours* const colours : { &m_Dimmed, &m_Bright })
    {
        ColourWires(*colours);
        if (look.seen < 1.0f)
        {
            // Coming or going, all of it is near the background.
            for (uint32_t& c : *colours)
            {
                c = Pack(Mix(kBackground, Unpack(c), look.seen));
            }
        }
    }
}

void MapPalette::ColourCopper(const MapLook& look)
{
    const LayerShares& shows = look.layers;
    const float sides = std::max(shows[static_cast<size_t>(Layer::Top)], shows[static_cast<size_t>(Layer::Bottom)]);
    const float plane = kPlaneAlone + (kPlaneUnder - kPlaneAlone) * sides;
    const float bright = 1.0f - kDarkest * look.dark;
    for (int i = 0; i < kOutsideCopper; ++i)
    {
        // What each layer has at a pixel, as tools/map.py put it into a byte.
        const float cover[kCopperLayers] = { kTrackCover[i & 3], i / 48 * 0.5f * plane, (i / 16 % 3) * 0.5f * plane,
                                             kTrackCover[i >> 2 & 3] };
        Colour c = kBackground;
        for (size_t layer = kCopperLayers; layer-- > 0;)
        {
            c = Mix(c, kCopper[layer], cover[layer] * shows[layer]);
        }
        m_Dimmed[static_cast<size_t>(i)] = Pack(Mix(kBackground, c, bright));
        m_Bright[static_cast<size_t>(i)] = Pack(c);
    }
    for (int i = kOutsideCopper; i < kPictureColours; ++i)
    {
        m_Dimmed[static_cast<size_t>(i)] = m_Bright[static_cast<size_t>(i)] =
            Pack(i == kHole ? kHoleColour : kBackground);
    }
}

void MapPalette::ColourSide(const MapLook& look)
{
    const auto& own = m_Own[static_cast<size_t>(look.side)];
    const float bright = 1.0f - kDarkest * look.dark;
    // The first is the background, which stays.
    m_Dimmed[0] = m_Bright[0] = own[0];
    for (size_t i = 1; i < own.size(); ++i)
    {
        const Colour c = Unpack(own[i]);
        const Colour dim = Mix(kBackground, c, bright);
        m_Dimmed[i] = Pack(dim);
        // A part is bright, not the board that shows around it: that is the
        // only red there is.
        const float other = std::max(c.g, c.b);
        const float red = std::clamp((c.r - other * 1.9f) / (other * 0.8f + 1.0f), 0.0f, 1.0f);
        m_Bright[i] = Pack(Mix(c, dim, red));
    }
}

void MapPalette::ColourWires(Colours& colours) const
{
    const auto levels = [&colours](int first, int backdrop, int count)
    { return std::span(colours).subspan(static_cast<size_t>(first + backdrop * count), static_cast<size_t>(count)); };

    for (int backdrop = 0; backdrop < kBackdrops; ++backdrop)
    {
        const Colour behind = Average(colours, m_Edges[static_cast<size_t>(backdrop)]);
        MixLevels(levels(kNearWire, backdrop, kLevels), behind, m_IsGroundAlone ? kGroundLight : kNearLight);
        if (backdrop < kFarBackdrops)
        {
            MixLevels(levels(kFarWire, backdrop, kLevels), behind, kFarLight);
        }
    }
    MixLevels(levels(kNearWire, kOverFarWire, kLevels), kFarLight, kNearLight);
    for (int backdrop = 0; backdrop < kGroundBackdrops; ++backdrop)
    {
        const Colour behind = Average(colours, m_Edges[static_cast<size_t>(kBackdrops + backdrop)]);
        MixLevels(levels(kGroundWire, backdrop, kGroundLevels), behind, kGroundLight);
    }
}
