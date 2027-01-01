#pragma once

#include "Geometry.h"

#include <deki/providers/Buffer.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

/// One picture of the map, a byte a pixel, and the light painted for it.
///
/// Wires are painted beside the picture, in square tiles of it, and put into it
/// once those in view are done: half painted ones are never seen. They go in
/// from where the light starts outwards, a ring wider each frame. What was
/// there moves to the tiles, and back when the light goes off.
class MapPicture
{
public:
    static constexpr int kTile = 32;
    // A reach of everywhere.
    static constexpr uint16_t kAll = 0xFFFF;

    /// Makes room for it, at `scale` pixels a millimetre. False when there is
    /// no memory.
    bool Allocate(int width, int height, float scale);

    uint8_t* Pixels() { return m_Pixels.Data(); }
    const uint8_t* Pixels() const { return m_Pixels.Data(); }
    int Width() const { return m_Width; }
    int Height() const { return m_Height; }
    float Scale() const { return m_Scale; }

    /// Where to paint row `y` of the tile with column `x` in it: what comes
    /// back is indexed by x, up to the tile's end. A tile is taken the first
    /// time, with what the picture has there. Null when there is no memory.
    uint8_t* PaintRow(int x, int y)
    {
        const int column = x / kTile;
        const int cell = y / kTile * m_Across + column;
        size_t tile = m_TileAt.Data()[cell];
        if (tile == 0)
        {
            tile = TakeTile(cell);
            if (tile == 0)
            {
                return nullptr;
            }
        }
        // Once all the light is in the picture, more goes straight into it.
        return m_Tiles.Data()[tile - 1].reach == kAll ? m_Pixels.Data() + static_cast<size_t>(y) * m_Width
                                                      : BytesOf(tile - 1) + y % kTile * kTile - column * kTile;
    }

    /// Starts a new light, from a place on the map in millimetres.
    void StartLight(Point place);
    /// Puts what is painted into the picture as far as `reach` pixels from
    /// where the light starts, and what was there back beyond it: in `view`
    /// (millimetres) at once, elsewhere until the time `until`
    /// (Deki::Time::GetTimeUs). True once all is.
    bool Reveal(uint16_t reach, const Box& view, uint64_t until);
    uint16_t Reach() const { return m_Reach; }

    /// The light is over: Erase takes it out.
    void EndLight();
    /// True while some of an old light is still in it.
    bool IsStale() const { return m_IsStale; }
    /// Puts back what was there before the light, like Reveal, and then gives
    /// the tiles back. False when `until` came first.
    bool Erase(const Box& view, uint64_t until = UINT64_MAX);

    /// How many of the light's tracks are painted (WireLight).
    size_t Painted() const { return m_Painted; }
    void SetPainted(size_t count) { m_Painted = count; }
    /// Whether enough is painted for the light to be seen in it.
    bool IsLit() const { return m_IsLit; }
    void SetLit() { m_IsLit = true; }

private:
    static constexpr size_t kTileBytes = kTile * kTile;
    static constexpr size_t kTilesInBlock = 32;

    struct Tile
    {
        // Which square of the picture, by rows.
        uint16_t cell;
        // How far the light is in the picture here, in pixels from its start.
        // Beyond that the tile has it.
        uint16_t reach;
    };

    uint8_t* BytesOf(size_t tile) { return m_Blocks[tile / kTilesInBlock].Data() + tile % kTilesInBlock * kTileBytes; }
    uint8_t* PixelsOf(const Tile& tile);
    int RowsOf(const Tile& tile) const;
    /// The new tile's number and one more, or 0 when there is no memory.
    size_t TakeTile(int cell);
    void RevealTile(size_t index, uint16_t reach);
    void SwapTile(size_t index);
    /// Swaps only the ring between two distances from where the light starts.
    void SwapRing(size_t index, uint16_t inner, uint16_t outer);

    Deki::Buffer<uint8_t> m_Pixels;
    int m_Width = 0;
    int m_Height = 0;
    // Tiles in a row of the picture.
    int m_Across = 0;
    float m_Scale = 0.0f;

    // For each square of the picture its tile and one more, or 0.
    Deki::Buffer<uint16_t> m_TileAt;
    Deki::Buffer<Tile> m_Tiles;
    size_t m_TileCount = 0;
    std::vector<Deki::Buffer<uint8_t>> m_Blocks;

    // Where the light starts, in pixels of the picture.
    Point m_From;
    uint16_t m_Reach = 0;
    size_t m_Painted = 0;
    bool m_IsLit = false;
    bool m_IsStale = false;
};
