#include "BoardMap.h"

#include "Screen.h"
#include "map/MapFile.h"

#include <deki/Engine.h>
#include <deki/LogSystem.h>
#include <deki/Object.h>

#include <algorithm>
#include <cmath>

namespace
{
// How wide the end of running light glows, in millimetres.
constexpr float kGlowWidth = 1.2f;

int GlowPixels(float scale)
{
    return static_cast<int>(std::lround(kGlowWidth * scale)) | 1;
}

/// A dot, bright in the middle and soft around it.
std::vector<uint8_t> MakeGlow(int across)
{
    std::vector<uint8_t> glow;
    glow.reserve(static_cast<size_t>(across) * across);
    const float half = across * 0.5f;
    for (int y = 0; y < across; ++y)
    {
        for (int x = 0; x < across; ++x)
        {
            const float away = std::min(std::hypot(x + 0.5f - half, y + 0.5f - half) / half, 1.0f);
            const float core = std::clamp((0.3f - away) * half + 0.5f, 0.0f, 1.0f);
            const float halo = (1.0f - away) * (1.0f - away) * 0.6f;
            glow.push_back(static_cast<uint8_t>(std::max(core, halo) * 255.0f));
        }
    }
    return glow;
}
}  // namespace

// ----------------------------------------------------------------------------
// The pictures
// ----------------------------------------------------------------------------

bool BoardMap::Load()
{
    if (m_Loaded || m_Failed)
    {
        return m_Loaded;
    }
    Deki::AssetRef<Deki2D::Sprite>* const files[kSides] = { &frontImage, &backImage, &copperImage };
    if (m_SidesReady == 0)
    {
        // Room for all of them before the first packed one is given back:
        // those leave gaps too small for the next picture.
        for (int side = 0; side < kSides && !m_Failed; ++side)
        {
            m_Failed = !MakeRoom(static_cast<Side>(side), files[side]->Get());
        }
    }
    auto& file = *files[m_SidesReady];
    m_Failed = m_Failed || !Unpack(static_cast<Side>(m_SidesReady), file.Get());
    // The packed one is not needed again, and its room is for the next. A bare
    // {} would be a null pointer, and the reference would still name its file.
    file = Deki::AssetRef<Deki2D::Sprite>();
#ifndef DEKI_EDITOR
    // The editor keeps its assets to itself.
    Deki::Engine::GetInstance().ReleaseUnusedAssets();
#endif
    ++m_SidesReady;
    m_Loaded = !m_Failed && m_SidesReady == kSides;
    m_Changed = true;
    return m_Loaded;
}

bool BoardMap::MakeRoom(Side side, const Deki2D::Sprite* file)
{
    const auto packed = MapFile::Open(file ? file->data : nullptr);
    if (!packed)
    {
        DEKI_LOG_ERROR("BoardMap: picture %d is not one of tools/map.py's", static_cast<int>(side));
        return false;
    }
    for (size_t size = 0; size < kMapSizes; ++size)
    {
        const auto [width, height] = packed->GetDimensions(static_cast<int>(size));
        if (!m_Pictures[static_cast<size_t>(side)][size].Allocate(width, height, kMapScales[size]))
        {
            DEKI_LOG_ERROR("BoardMap: no memory for picture %d, %d x %d", static_cast<int>(side), width, height);
            return false;
        }
    }
    return true;
}

bool BoardMap::Unpack(Side side, const Deki2D::Sprite* file)
{
    const auto packed = MapFile::Open(file ? file->data : nullptr);
    for (size_t size = 0; size < kMapSizes; ++size)
    {
        MapPicture& picture = m_Pictures[static_cast<size_t>(side)][size];
        const size_t bytes = static_cast<size_t>(picture.Width()) * picture.Height();
        if (!packed || !packed->Unpack(static_cast<int>(size), { picture.Pixels(), bytes }))
        {
            DEKI_LOG_ERROR("BoardMap: picture %d is damaged", static_cast<int>(side));
            return false;
        }
    }
    if (side != Side::Copper)
    {
        packed->ReadColours(m_Palette.OwnColours(side));
    }
    return true;
}

// ----------------------------------------------------------------------------
// Looking
// ----------------------------------------------------------------------------

void BoardMap::Fit(float width, float height, float density, bool isSmooth)
{
    areaWidth = static_cast<int32_t>(std::ceil(width));
    areaHeight = static_cast<int32_t>(std::ceil(height));
    m_View.areaWidth = width;
    m_View.areaHeight = height;
    m_Density = density;
    m_IsSmooth = isSmooth;
    m_Changed = true;
}

void BoardMap::Look(Point middle, float scale)
{
    m_Changed = m_Changed || middle != m_View.middle || scale != m_View.scale;
    m_View.middle = middle;
    m_View.scale = scale;
}

void BoardMap::Show(Side side, float seen)
{
    m_Changed = m_Changed || side != m_View.side || seen != m_Look.seen;
    m_View.side = m_Look.side = side;
    m_Look.seen = seen;
}

void BoardMap::Darken(float dark)
{
    m_Changed = m_Changed || dark != m_Look.dark;
    m_Look.dark = dark;
}

void BoardMap::ShowLayers(const LayerShares& shares)
{
    m_Changed = m_Changed || (shares != m_Look.layers && m_View.side == Side::Copper);
    m_Look.layers = shares;
}

bool BoardMap::IsGroundAt(Point screen) const
{
    if (m_View.NetAt(screen, m_Look.layers, kBoardGround) >= 0)
    {
        return true;
    }
    if (m_View.side != Side::Copper || !m_Loaded || !IsUnlit())
    {
        return false;
    }
    // The copper's own picture says where it fills.
    const Point place = m_View.FromScreen(screen);
    const MapPicture& picture = m_Pictures[static_cast<size_t>(Side::Copper)][0];
    const int x = static_cast<int>(place.x * picture.Scale());
    const int y = static_cast<int>(place.y * picture.Scale());
    if (place.x < 0.0f || place.y < 0.0f || x >= picture.Width() || y >= picture.Height())
    {
        return false;
    }
    const auto shows = [this](Layer layer) { return m_Look.layers[static_cast<size_t>(layer)] > 0.5f; };
    return IsGroundFill(picture.Pixels()[static_cast<size_t>(y) * picture.Width() + x], shows(Layer::Top),
                        shows(Layer::Ground), shows(Layer::Bottom));
}

// ----------------------------------------------------------------------------
// Light in the wires
// ----------------------------------------------------------------------------

void BoardMap::Light(const WireChoice& choice, std::span<const uint16_t> parts, Point goal, float scale)
{
    Unlight();
    MapView there = m_View;
    there.middle = goal;
    there.scale = scale;
    m_Light.Start(choice, there);
    m_BrightParts.assign(parts.begin(), parts.end());
}

void BoardMap::Unlight()
{
    m_Light.Stop();
    m_BrightParts.clear();
    m_Changed = true;
}

// ----------------------------------------------------------------------------
// Drawing
// ----------------------------------------------------------------------------

void BoardMap::Animate(float seconds)
{
    if (!m_Loaded)
    {
        return;
    }
    const int wanted = SizeFor(m_View.scale);
    if (m_Light.Animate(m_View, { .shown = m_ShownSize, .wanted = wanted, .goal = SizeFor(m_GoalScale) }, seconds))
    {
        m_Changed = true;
    }
    SwitchSize(wanted);
    if (!m_Changed)
    {
        return;
    }
    m_Changed = false;
    m_Palette.Update(m_Look);
    FindPieces();
    ++m_Version;
    const float times = m_View.scale / Shown().Scale();
    GetOwner()->SetScale(times, times);
}

void BoardMap::SwitchSize(int wanted)
{
    const MapPicture& next = m_Pictures[static_cast<size_t>(m_View.side)][static_cast<size_t>(wanted)];
    if (wanted != m_ShownSize && !next.IsStale() && (next.Light().isLit || !Shown().Light().isLit))
    {
        m_ShownSize = wanted;
        m_Changed = true;
    }
}

void BoardMap::FindPieces()
{
    m_Pieces.clear();
    AddPiece({ 0.0f, 0.0f, kMapWidth, kMapHeight }, PieceKind::Board);
    AddHeads();
    if (m_Look.dark <= 0.0f || m_View.side == Side::Copper)
    {
        return;
    }
    // The parts that stay bright, drawn over the dark board.
    constexpr float kRoom = 0.12f;
    for (const uint16_t index : m_BrightParts)
    {
        const BoardPart& part = kBoardParts[index];
        if (m_View.Shows(part))
        {
            const Box box = m_View.BoxOf(part);
            AddPiece({ box.left - kRoom, box.top - kRoom, box.right + kRoom, box.bottom + kRoom },
                     PieceKind::BrightPart);
        }
    }
}

void BoardMap::AddHeads()
{
    const size_t size = static_cast<size_t>(m_ShownSize);
    std::vector<uint8_t>& glow = m_Glows[size];
    const int across = GlowPixels(Shown().Scale());
    if (glow.empty())
    {
        glow = MakeGlow(across);
    }
    const Point origin = Origin();
    for (const WireLight::Head& head : m_Light.Heads())
    {
        m_Pieces.push_back({
            .pixels = glow.data(),
            .width = across,
            .height = across,
            .stride = across,
            .middle = PlaceOf({ origin.x + head.place.x * m_View.scale, origin.y + head.place.y * m_View.scale }),
            .kind = PieceKind::Head,
            .colour = head.colour,
            .alpha = static_cast<uint8_t>(m_Light.HeadsShown() * m_Look.seen * 255.0f),
        });
    }
}

Point BoardMap::PlaceOf(Point screen)
{
    return { (screen.x - kScreenWidth * 0.5f) / kPixelsPerMeter, (kScreenHeight * 0.5f - screen.y) / kPixelsPerMeter };
}

Point BoardMap::Origin() const
{
    const Point origin = { m_View.areaWidth * 0.5f - m_View.middle.x * m_View.scale,
                           m_View.areaHeight * 0.5f - m_View.middle.y * m_View.scale };
    // At its own size in whole pixels, or the picture would be drawn between them.
    return m_View.scale == Shown().Scale() && !m_IsSmooth ? Point{ std::round(origin.x), std::round(origin.y) }
                                                          : origin;
}

void BoardMap::AddPiece(const Box& box, PieceKind kind)
{
    // In the picture's own pixels, only those on the screen.
    const MapPicture& picture = Shown();
    const float own = picture.Scale();
    const float times = m_View.scale / own;
    const Point origin = Origin();
    const int left = std::max({ 0, static_cast<int>(std::ceil(-origin.x / times)), static_cast<int>(box.left * own) });
    const int top = std::max({ 0, static_cast<int>(std::ceil(-origin.y / times)), static_cast<int>(box.top * own) });
    const int right = std::min(
        { picture.Width(), static_cast<int>((areaWidth - origin.x) / times), static_cast<int>(box.right * own) });
    const int bottom = std::min(
        { picture.Height(), static_cast<int>((areaHeight - origin.y) / times), static_cast<int>(box.bottom * own) });
    if (right <= left || bottom <= top)
    {
        return;
    }
    m_Pieces.push_back({
        .pixels = picture.Pixels() + static_cast<size_t>(top) * picture.Width() + left,
        .width = right - left,
        .height = bottom - top,
        .stride = picture.Width(),
        .middle = PlaceOf({ origin.x + (left + right) * 0.5f * times, origin.y + (top + bottom) * 0.5f * times }),
        .kind = kind,
    });
}

bool BoardMap::GetContentExtents(float& outWidth, float& outHeight) const
{
    outWidth = areaWidth / kPixelsPerMeter;
    outHeight = areaHeight / kPixelsPerMeter;
    return true;
}

void BoardMap::GetPiecePlace(uint32_t index, float& outX, float& outY, int32_t& outSortingOrder) const
{
    outX = outY = 0.0f;
    outSortingOrder = sortingOrder;
    if (index < m_Pieces.size())
    {
        // The object's scale applies to it.
        const Piece& piece = m_Pieces[index];
        outX = piece.middle.x / GetOwner()->GetScaleX();
        outY = piece.middle.y / GetOwner()->GetScaleY();
        outSortingOrder = sortingOrder + static_cast<int32_t>(piece.kind);
    }
}

bool BoardMap::GetPieceExtents(uint32_t index, float& outWidth, float& outHeight) const
{
    outWidth = outHeight = 0.0f;
    if (index < m_Pieces.size())
    {
        outWidth = m_Pieces[index].width / kPixelsPerMeter;
        outHeight = m_Pieces[index].height / kPixelsPerMeter;
    }
    return true;
}

bool BoardMap::RenderPieceContent(uint32_t index, const Deki::Object*, QuadBlit::Source& outSource, float& outPivotX,
                                  float& outPivotY, uint8_t& outTintR, uint8_t& outTintG, uint8_t& outTintB,
                                  uint8_t& outTintA)
{
    if (index >= m_Pieces.size())
    {
        return false;
    }
    const Piece& piece = m_Pieces[index];
    const bool isHead = piece.kind == PieceKind::Head;
    outSource = QuadBlit::MakeSource(piece.pixels, piece.width, piece.height,
                                     isHead ? QuadBlit::PixelLayout::Alpha8() : QuadBlit::PixelLayout::Index8());
    if (!isHead)
    {
        outSource.palette = piece.kind == PieceKind::BrightPart ? m_Palette.Bright() : m_Palette.Dimmed();
    }
    outSource.stride = piece.stride;
    outSource.pixelsPerMeter = kPixelsPerMeter;
    outSource.filter = m_IsSmooth || isHead ? Deki::TextureFilter::Bilinear : Deki::TextureFilter::Point;
    outPivotX = outPivotY = 0.5f;
    outTintR = static_cast<uint8_t>(piece.colour >> 16);
    outTintG = static_cast<uint8_t>(piece.colour >> 8);
    outTintB = static_cast<uint8_t>(piece.colour);
    outTintA = piece.alpha;
    return true;
}

bool BoardMap::GetPieceVersion(uint32_t, uint32_t& outVersion) const
{
    outVersion = m_Version;
    return true;
}
