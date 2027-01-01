#pragma once

#include "Geometry.h"

#include <deki/providers/Buffer.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

/// One picture of the map, a byte a pixel, and the light painted for it.
///
/// Wires are painted straight into it, a little farther each frame. What was
/// there is kept in square tiles, and put back when the light goes off.
class MapPicture
{
public:
    static constexpr int kTile = 32;

    /// How far the light is painted (WireLight).
    struct Progress
    {
        // In millimetres of the wires' length. All up to `reach` is there, and
        // of what is between that and `goal` the tracks before `next`.
        float reach = 0.0f;
        float goal = 0.0f;
        size_t next = 0;
        // Enough of it for the light to be seen in this picture.
        bool isLit = false;
    };

    /// Makes room for it, at `scale` pixels a millimetre. False when there is
    /// no memory.
    bool Allocate(int width, int height, float scale);

    uint8_t* Pixels() { return m_Pixels.Data(); }
    const uint8_t* Pixels() const { return m_Pixels.Data(); }
    int Width() const { return m_Width; }
    int Height() const { return m_Height; }
    float Scale() const { return m_Scale; }

    /// Where to paint row `y` of the tile with column `x` in it: what comes
    /// back is indexed by x, up to the tile's end. The first time the tile
    /// keeps what the picture has there. Null when there is no memory.
    uint8_t* PaintRow(int x, int y)
    {
        const int cell = y / kTile * m_Across + x / kTile;
        if (m_IsKept.Data()[cell] == 0 && !KeepTile(cell))
        {
            return nullptr;
        }
        return m_Pixels.Data() + static_cast<size_t>(y) * m_Width;
    }

    /// The light is over: Erase takes it out.
    void EndLight();
    /// True while some of an old light is still in it.
    bool IsStale() const { return m_IsStale; }
    /// Puts back what was there before the light: in `view` (millimetres) at
    /// once, elsewhere until the time `until` (Deki::Time::GetTimeUs). False
    /// when that came first.
    bool Erase(const Box& view, uint64_t until = UINT64_MAX);

    Progress& Light() { return m_Progress; }
    const Progress& Light() const { return m_Progress; }

private:
    static constexpr size_t kTileBytes = kTile * kTile;
    static constexpr size_t kTilesInBlock = 32;

    struct Tile
    {
        // Which square of the picture, by rows.
        uint16_t cell;
        // What it keeps is in the picture again.
        bool isBack;
    };

    uint8_t* BytesOf(size_t tile) { return m_Blocks[tile / kTilesInBlock].Data() + tile % kTilesInBlock * kTileBytes; }
    uint8_t* PixelsOf(const Tile& tile);
    int RowsOf(const Tile& tile) const;
    /// False when there is no memory.
    bool KeepTile(int cell);
    void PutBack(size_t index);

    Deki::Buffer<uint8_t> m_Pixels;
    int m_Width = 0;
    int m_Height = 0;
    // Tiles in a row of the picture.
    int m_Across = 0;
    float m_Scale = 0.0f;

    // For each square of the picture 1 if a tile keeps it.
    Deki::Buffer<uint8_t> m_IsKept;
    Deki::Buffer<Tile> m_Tiles;
    size_t m_TileCount = 0;
    std::vector<Deki::Buffer<uint8_t>> m_Blocks;

    Progress m_Progress;
    bool m_IsStale = false;
};
