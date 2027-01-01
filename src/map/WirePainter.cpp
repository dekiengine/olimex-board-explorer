#include "map/WirePainter.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>

// A large chip has more than two thousand tracks, so this is what decides how
// fast they light up. What is the same for a whole track is worked out once
// (Stroke), what is the same for a row once a row (Row), and the pixels a wire
// covers whole are filled in one go.

namespace
{
// How round the corners of a pad are, in millimetres.
constexpr float kPadCorner = 0.1f;
// Never thinner than this many pixels.
constexpr float kThinnest = 1.5f;
// Whole numbers stand for parts of a level: this many to one.
constexpr float kFixed = 65536.0f;
constexpr int kFixedBits = 16;
constexpr int kWholeLevel = kLevels - 1;

enum class WireKind : uint8_t
{
    Near,
    Far,
    Ground,
};

/// A track as it lies in the picture, in millimetres from where it starts.
struct Stroke
{
    Stroke(const MapPicture& picture, const MapView& view, const BoardTrack& track, Stretch stretch);

    // Pixels a millimetre, and millimetres a pixel.
    float scale;
    float pixel;
    Point start;
    // Which way it goes, and how much along x and y for one across it.
    Point along;
    float overX;
    float overY;
    bool isSlanted;
    float halfLength;
    // How far it goes to each side, with the soft edge.
    float reach;
    // A box with round corners: how far its straight part goes from its
    // middle, and how far around that the wire goes. A track's is a line.
    float halfAlong;
    float halfAcross;
    float outer;
    // Nearer than this a pixel is all wire.
    float inner;
    float innerSquare;
    float outerSquare;
    // The same for both directions, a little less so that the edges stay as they are.
    float wholeAlong;
    float wholeAcross;
    // Levels for each millimetre farther in.
    float steps;
    // In whole numbers: the level in its middle, and how it changes a pixel along x.
    int32_t middleLevel;
    int32_t levelStep;
    // The pixels it can be on.
    int left;
    int right;
    int top;
    int bottom;
};

Stroke::Stroke(const MapPicture& picture, const MapView& view, const BoardTrack& track, Stretch stretch)
    : scale(picture.Scale()),
      pixel(1.0f / scale),
      start(view.FromBoard(track.Start()))
{
    Point end = view.FromBoard(track.End());
    const float whole = track.Length();
    along = whole > 0.0f ? Point{ (end.x - start.x) / whole, (end.y - start.y) / whole } : Point{ 1.0f, 0.0f };
    const float length = stretch.to - stretch.from;
    start = { start.x + along.x * stretch.from, start.y + along.y * stretch.from };
    end = { start.x + along.x * length, start.y + along.y * length };
    isSlanted = std::fabs(along.y) > 0.001f;
    overX = std::fabs(along.x) > 0.001f ? 1.0f / along.x : 0.0f;
    overY = isSlanted ? 1.0f / along.y : 0.0f;
    halfLength = length * 0.5f;

    const float half = std::max(track.width * 0.005f, pixel * (kThinnest * 0.5f));
    const float round = track.isSquare ? std::min(half, kPadCorner) : half;
    reach = half + pixel * 0.5f;
    halfAlong = halfLength + half - round;
    halfAcross = half - round;
    outer = round + pixel * 0.5f;
    inner = std::max(0.0f, outer - pixel * (kLevels - 0.5f) / kLevels);
    innerSquare = inner * inner;
    outerSquare = outer * outer;
    wholeAlong = halfAlong - pixel * 0.02f;
    wholeAcross = halfAcross + inner - pixel * 0.02f;
    steps = scale * kLevels;
    middleLevel = static_cast<int32_t>(((outer + halfAcross) * steps + 0.5f) * kFixed);
    levelStep = static_cast<int32_t>(-along.y * pixel * steps * kFixed);

    // A pad's corners are farther out than its sides, turned as it may be.
    const float around = track.isSquare ? reach * 1.42f : reach;
    left = std::max(0, static_cast<int>((std::min(start.x, end.x) - around) * scale));
    right = std::min(picture.Width() - 1, static_cast<int>((std::max(start.x, end.x) + around) * scale) + 1);
    top = std::max(0, static_cast<int>((std::min(start.y, end.y) - around) * scale));
    bottom = std::min(picture.Height() - 1, static_cast<int>((std::max(start.y, end.y) + around) * scale) + 1);
}

/// What a row of pixels has of a stroke.
struct Row
{
    /// Cuts what is between `low` and `high` down to where |value + over * x|
    /// is no more than `reach`, `over` being given as one over it.
    static void Narrow(float& low, float& high, float value, float over, float reach);

    Row(const Stroke& stroke, int y);

    bool IsEmpty() const { return to < from; }

    // The first and the last pixel it can be on.
    int from;
    int to;
    // Between its ends, where the level goes in even steps: from the first up
    // to the last.
    int evenFrom;
    int evenTo;
    // Where it covers the pixels whole.
    int wholeFrom;
    int wholeTo;
    // Along the stroke from its middle and across it, where x is its start.
    float along;
    float across;
    // Across it at the picture's left edge, in levels as whole numbers.
    int32_t acrossLevel;
};

void Row::Narrow(float& low, float& high, float value, float over, float reach)
{
    if (over == 0.0f)
    {
        // The same all along the row: all of it, or nothing.
        if (std::fabs(value) > reach - 0.001f * std::max(std::fabs(low), std::fabs(high)))
        {
            high = low - 1.0f;
        }
        return;
    }
    const float a = (-reach - value) * over;
    const float b = (reach - value) * over;
    low = std::max(low, std::min(a, b));
    high = std::min(high, std::max(a, b));
}

Row::Row(const Stroke& s, int y)
    : from(s.left),
      to(s.right)
{
    const float py = (y + 0.5f) * s.pixel - s.start.y;
    if (s.isSlanted)
    {
        const float middle = py * s.along.x * s.overY;
        const float reach = s.reach * std::fabs(s.overY);
        from = std::max(from, static_cast<int>((middle - reach + s.start.x) * s.scale + 0.49f));
        to = std::min(to, static_cast<int>((middle + reach + s.start.x) * s.scale - 0.49f));
    }
    if (IsEmpty())
    {
        return;
    }
    along = py * s.along.y - s.halfLength;
    across = py * s.along.x;

    const auto xAt = [&s](int x) { return (x + 0.5f) * s.pixel - s.start.x; };
    float low = xAt(from);
    float high = xAt(to);
    acrossLevel = static_cast<int32_t>((across - low * s.along.y) * s.steps * kFixed) - from * s.levelStep;
    const auto toPixels = [&](int& first, int& end)
    {
        const bool any = high >= low;
        first = any ? static_cast<int>((low + s.start.x) * s.scale + 0.49f) : to + 1;
        end = any ? static_cast<int>((high + s.start.x) * s.scale + 0.5f) : to + 1;
    };
    Narrow(low, high, along, s.overX, s.wholeAlong);
    toPixels(evenFrom, evenTo);
    Narrow(low, high, across, -s.overY, s.wholeAcross);
    toPixels(wholeFrom, wholeTo);
}

/// How much of a pixel the stroke covers, as a level, or -1 for nothing.
[[gnu::always_inline]] inline int LevelAt(const Stroke& s, const Row& row, int x)
{
    if (x >= row.evenFrom && x < row.evenTo)
    {
        return std::min((s.middleLevel - std::abs(row.acrossLevel + x * s.levelStep)) >> kFixedBits,
                        static_cast<int32_t>(kLevels)) -
               1;
    }
    // At its ends: by how far it is from the straight part.
    const float px = (x + 0.5f) * s.pixel - s.start.x;
    const float pastEnd = std::max(0.0f, std::fabs(px * s.along.x + row.along) - s.halfAlong);
    const float pastSide = std::max(0.0f, std::fabs(row.across - px * s.along.y) - s.halfAcross);
    const float square = pastEnd * pastEnd + pastSide * pastSide;
    if (square <= s.innerSquare)
    {
        return kWholeLevel;
    }
    if (square >= s.outerSquare)
    {
        return -1;
    }
    const float away = pastEnd > 0.0f ? std::sqrt(square) : pastSide;
    return std::min(static_cast<int>((s.outer - away) * s.steps + 0.5f), kLevels) - 1;
}

constexpr uint8_t ByteOf(int first, int backdrop, int level, int levels = kLevels)
{
    return static_cast<uint8_t>(first + backdrop * levels + level);
}

// One pixel at a wire's edge. Where two meet, the fuller one shows, near ones
// over far ones and both over the ground, and what is below them all stays
// what they are mixed with.

[[gnu::always_inline]] inline void PaintNearEdge(uint8_t& pixel, int level, MapPalette& palette)
{
    const int was = pixel;
    int backdrop;
    if (was < kPictureColours)
    {
        backdrop = palette.BackdropOf(pixel);
        palette.CountEdge(backdrop, pixel);
    }
    else if (was >= kGroundWire)
    {
        backdrop = (was - kGroundWire) / kGroundLevels * (kBackdrops / 2);
    }
    else if (was >= kFarWire)
    {
        const int far = was - kFarWire;
        backdrop = far % kLevels >= kLevels / 2 ? kOverFarWire : far / kLevels;
    }
    else
    {
        const int near = was - kNearWire;
        if (near % kLevels >= level)
        {
            return;
        }
        backdrop = near / kLevels;
    }
    pixel = ByteOf(kNearWire, backdrop, level);
}

[[gnu::always_inline]] inline void PaintFarEdge(uint8_t& pixel, int level, MapPalette& palette)
{
    const int was = pixel;
    if (was < kPictureColours)
    {
        const int backdrop = std::min(palette.BackdropOf(pixel), kFarBackdrops - 1);
        palette.CountEdge(backdrop, pixel);
        pixel = ByteOf(kFarWire, backdrop, level);
    }
    else if (was >= kGroundWire)
    {
        // Under the ground.
    }
    else if (was >= kFarWire)
    {
        const int far = was - kFarWire;
        if (far % kLevels < level)
        {
            pixel = ByteOf(kFarWire, far / kLevels, level);
        }
    }
    else
    {
        // Under a near wire: seen at that one's edge.
        const int near = was - kNearWire;
        if (level >= kLevels / 2 && near < kOverFarWire * kLevels && near % kLevels != kWholeLevel)
        {
            pixel = ByteOf(kNearWire, kOverFarWire, near % kLevels);
        }
    }
}

[[gnu::always_inline]] inline void PaintGroundEdge(uint8_t& pixel, int level, MapPalette& palette)
{
    const int was = pixel;
    const int groundLevel = (level * (kGroundLevels - 1) + kLevels / 2) / kWholeLevel;
    if (was < kPictureColours)
    {
        const int backdrop = palette.GroundBackdropOf(pixel);
        palette.CountGroundEdge(backdrop, pixel);
        pixel = ByteOf(kGroundWire, backdrop, groundLevel, kGroundLevels);
    }
    else if (was >= kGroundWire)
    {
        const int ground = was - kGroundWire;
        if (ground % kGroundLevels < groundLevel)
        {
            pixel = ByteOf(kGroundWire, ground / kGroundLevels, groundLevel, kGroundLevels);
        }
    }
    else if (was >= kFarWire && level >= kLevels / 2)
    {
        pixel = ByteOf(kGroundWire, 0, groundLevel, kGroundLevels);
    }
}

[[gnu::always_inline]] inline void PaintEdge(uint8_t& pixel, int level, WireKind kind, MapPalette& palette)
{
    switch (kind)
    {
        case WireKind::Near: PaintNearEdge(pixel, level, palette); break;
        case WireKind::Far: PaintFarEdge(pixel, level, palette); break;
        case WireKind::Ground: PaintGroundEdge(pixel, level, palette); break;
    }
}

/// Pixels that a wire covers whole.
void FillWhole(uint8_t* pixels, int count, WireKind kind, const MapPalette& palette)
{
    if (kind == WireKind::Near)
    {
        // Over all there is.
        std::memset(pixels, ByteOf(kNearWire, 0, kWholeLevel), static_cast<size_t>(count));
        return;
    }
    for (uint8_t& pixel : std::span(pixels, static_cast<size_t>(count)))
    {
        const int was = pixel;
        const bool isPicture = was < kPictureColours;
        if (kind == WireKind::Ground)
        {
            if (isPicture || was >= kFarWire)
            {
                const int backdrop = isPicture ? palette.GroundBackdropOf(pixel) : 0;
                pixel = ByteOf(kGroundWire, backdrop, kGroundLevels - 1, kGroundLevels);
            }
        }
        else if (isPicture || (was >= kFarWire && was < kGroundWire))
        {
            pixel = ByteOf(kFarWire, 0, kWholeLevel);
        }
        else if (const int near = was - kNearWire; near < kOverFarWire * kLevels && near % kLevels != kWholeLevel)
        {
            // Seen at the edge of a near wire.
            pixel = ByteOf(kNearWire, kOverFarWire, near % kLevels);
        }
    }
}

bool PaintRow(MapPicture& picture, MapPalette& palette, const Stroke& stroke, const Row& row, int y, WireKind kind)
{
    // Indexed by x, in the tile that ends at `tileEnd`.
    uint8_t* pixels = nullptr;
    int tileEnd = row.from;
    bool wasOn = false;
    for (int x = row.from; x <= row.to; ++x)
    {
        if (x == tileEnd)
        {
            pixels = picture.PaintRow(x, y);
            if (!pixels)
            {
                return false;
            }
            tileEnd = (x / MapPicture::kTile + 1) * MapPicture::kTile;
        }
        if (x >= row.wholeFrom && x < row.wholeTo)
        {
            const int end = std::min(tileEnd, row.wholeTo);
            FillWhole(pixels + x, end - x, kind, palette);
            wasOn = true;
            x = end - 1;
            continue;
        }
        const int level = LevelAt(stroke, row, x);
        if (level >= 0)
        {
            wasOn = true;
            PaintEdge(pixels[x], level, kind, palette);
        }
        else if (wasOn)
        {
            // Out of it again.
            break;
        }
    }
    return true;
}
}  // namespace

bool PaintWire(MapPicture& picture, MapPalette& palette, const MapView& view, const BoardTrack& track, Stretch stretch,
               bool isGround)
{
    const WireKind kind = isGround ? WireKind::Ground : view.Shows(track) ? WireKind::Near : WireKind::Far;
    const Stroke stroke(picture, view, track, stretch);
    for (int y = stroke.top; y <= stroke.bottom; ++y)
    {
        const Row row(stroke, y);
        if (!row.IsEmpty() && !PaintRow(picture, palette, stroke, row, y, kind))
        {
            return false;
        }
    }
    return true;
}
