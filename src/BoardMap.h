#pragma once

#include "map/MapPalette.h"
#include "map/MapView.h"
#include "map/WireLight.h"

#include "deki-2d/Sprite.h"
#include "deki-rendering/RendererComponent.h"

#include <deki/assets/AssetRef.h>
#include <deki/reflection/Property.h>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

/// The board seen from straight above, as a map: slid, zoomed, its wires lit,
/// its copper looked into. Every pixel is a number into a palette, so going
/// dark, light running along a wire and peeling the copper only change
/// colours, never the pictures.
DEKI_CATEGORY("App")
DEKI_DESCRIPTION("The board from above, slid and zoomed like a map.")
class BoardMap : public DekiRendering::RendererComponent
{
public:
    DEKI_EXPORT
    DEKI_TOOLTIP("The front, made by tools/map.py.")
    Deki::AssetRef<Deki2D::Sprite> frontImage;
    DEKI_EXPORT
    DEKI_TOOLTIP("The back, made by tools/map.py.")
    Deki::AssetRef<Deki2D::Sprite> backImage;
    DEKI_EXPORT
    DEKI_TOOLTIP("The four layers of copper, made by tools/map.py.")
    Deki::AssetRef<Deki2D::Sprite> copperImage;
    DEKI_EXPORT
    DEKI_TOOLTIP("The part of the screen it fills, in pixels from the left and the top.")
    int32_t areaWidth = 860;
    DEKI_EXPORT
    DEKI_TOOLTIP("Its height in pixels.")
    int32_t areaHeight = 720;

    /// For a screen with `density` of its own pixels in one of the map's. The
    /// pictures are then drawn at other sizes than their own, and smoothly.
    void Fit(float width, float height, float density, bool isSmooth);

    /// Unpacks the next of the pictures, a fifth of a second's work. True once
    /// all are there.
    bool Load();

    /// Puts `middle` in the middle, at `scale` pixels a millimetre.
    void Look(Point middle, float scale);
    /// The scale it is on its way to: the wires are painted for that one.
    void GoTo(float scale) { m_GoalScale = scale; }
    /// Which side shows, and how much of it: 1 all, 0 only the background.
    void Show(Side side, float seen);
    /// How dark all that is not lit is, 0 to 1.
    void Darken(float dark);
    /// How much of each layer of copper shows.
    void ShowLayers(const LayerShares& shares);
    /// What is on the screen, and where.
    const MapView& View() const { return m_View; }

    /// Lights wires, and keeps `parts` bright. Those near `goal`, where the
    /// map goes, at `scale` come first.
    void Light(const WireChoice& choice, std::span<const uint16_t> parts, Point goal, float scale);
    void Unlight();
    bool IsUnlit() const { return m_Light.IsOff() && m_BrightParts.empty(); }
    /// The picture shown has nothing of an earlier light on it.
    bool IsClean() const { return !Shown().IsStale(); }

    /// The wire at a place on the screen, or -1.
    int NetAt(Point screen) const { return m_View.NetAt(screen, m_Look.layers); }
    /// Whether it is ground there. In the copper also where that fills the board.
    bool IsGroundAt(Point screen) const;

    /// Each frame.
    void Animate(float seconds);

    bool GetContentExtents(float& outWidth, float& outHeight) const override;
    uint32_t GetPieceCount() const override { return m_Loaded ? static_cast<uint32_t>(m_Pieces.size()) : 1u; }
    void GetPiecePlace(uint32_t index, float& outX, float& outY, int32_t& outSortingOrder) const override;
    bool GetPieceExtents(uint32_t index, float& outWidth, float& outHeight) const override;
    bool RenderPieceContent(uint32_t index, const Deki::Object* owner, QuadBlit::Source& outSource, float& outPivotX,
                            float& outPivotY, uint8_t& outTintR, uint8_t& outTintG, uint8_t& outTintB,
                            uint8_t& outTintA) override;
    bool GetPieceVersion(uint32_t index, uint32_t& outVersion) const override;

private:
    enum class PieceKind : uint8_t
    {
        Board,
        BrightPart,
        // The end of light that runs along a wire.
        Head,
    };
    // A rectangle of a picture on the screen.
    struct Piece
    {
        const uint8_t* pixels = nullptr;
        int32_t width = 0;
        int32_t height = 0;
        int32_t stride = 0;
        // Its middle, in metres from the object.
        Point middle;
        PieceKind kind = PieceKind::Board;
        // 0xRRGGBB and 0 to 255, for a head.
        uint32_t colour = 0xFFFFFF;
        uint8_t alpha = 255;
    };

    const MapPicture& Shown() const
    {
        return m_Pictures[static_cast<size_t>(m_View.side)][static_cast<size_t>(m_ShownSize)];
    }
    bool MakeRoom(Side side, const Deki2D::Sprite* file);
    bool Unpack(Side side, const Deki2D::Sprite* file);
    /// Shows the picture that fits the scale, once it is as far as the one before.
    void SwitchSize(int wanted);
    /// The picture for a scale, on this screen.
    int SizeFor(float scale) const { return MapSizeFor(scale * m_Density); }
    void FindPieces();
    /// Adds what of `box`, in millimetres, is on the screen.
    void AddPiece(const Box& box, PieceKind kind);
    void AddHeads();
    /// Where the map's corner is on the screen.
    Point Origin() const;
    /// Where the object's pieces have a place on the screen, in metres.
    static Point PlaceOf(Point screen);

    MapPictures m_Pictures;
    MapPalette m_Palette;
    WireLight m_Light{ m_Pictures, m_Palette };
    std::vector<uint16_t> m_BrightParts;
    std::vector<Piece> m_Pieces;
    // A soft dot for each size of picture, its alpha.
    std::array<std::vector<uint8_t>, kMapSizes> m_Glows;

    MapView m_View;
    MapLook m_Look;
    float m_Density = 1.0f;
    bool m_IsSmooth = false;
    float m_GoalScale = kMapScales[0];
    int m_ShownSize = 0;

    // Sides unpacked.
    int m_SidesReady = 0;
    bool m_Loaded = false;
    bool m_Failed = false;
    bool m_Changed = true;
    uint32_t m_Version = 1;
};
