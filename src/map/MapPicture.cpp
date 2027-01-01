#include "map/MapPicture.h"

#include <deki/Time.h>
#include <deki/providers/Memory.h>

#include <cstring>
#include <utility>

bool MapPicture::Allocate(int width, int height, float scale)
{
    m_Width = width;
    m_Height = height;
    m_Scale = scale;
    m_Across = (width + kTile - 1) / kTile;
    const size_t cells = static_cast<size_t>(m_Across) * ((height + kTile - 1) / kTile);
    if (!m_Pixels.Allocate(static_cast<size_t>(width) * height, Deki::Memory::External) ||
        !m_IsKept.Allocate(cells, Deki::Memory::External) || !m_Tiles.Allocate(cells, Deki::Memory::External))
    {
        return false;
    }
    std::ranges::fill(m_IsKept, uint8_t{ 0 });
    return true;
}

uint8_t* MapPicture::PixelsOf(const Tile& tile)
{
    const int x = tile.cell % m_Across;
    const int y = tile.cell / m_Across;
    return m_Pixels.Data() + static_cast<size_t>(y) * kTile * m_Width + x * kTile;
}

int MapPicture::RowsOf(const Tile& tile) const
{
    return std::min(kTile, m_Height - tile.cell / m_Across * kTile);
}

bool MapPicture::KeepTile(int cell)
{
    if (m_TileCount == m_Blocks.size() * kTilesInBlock)
    {
        Deki::Buffer<uint8_t> block;
        if (!block.Allocate(kTilesInBlock * kTileBytes, Deki::Memory::External))
        {
            return false;
        }
        m_Blocks.push_back(std::move(block));
    }
    const size_t index = m_TileCount++;
    Tile& tile = m_Tiles[index];
    tile = { static_cast<uint16_t>(cell), false };
    uint8_t* to = BytesOf(index);
    const uint8_t* from = PixelsOf(tile);
    for (int row = RowsOf(tile); row > 0; --row, to += kTile, from += m_Width)
    {
        std::memcpy(to, from, kTile);
    }
    m_IsKept[static_cast<size_t>(cell)] = 1;
    return true;
}

void MapPicture::PutBack(size_t index)
{
    Tile& tile = m_Tiles[index];
    tile.isBack = true;
    const uint8_t* from = BytesOf(index);
    uint8_t* to = PixelsOf(tile);
    for (int row = RowsOf(tile); row > 0; --row, from += kTile, to += m_Width)
    {
        std::memcpy(to, from, kTile);
    }
}

void MapPicture::EndLight()
{
    m_IsStale = m_TileCount > 0;
    m_Progress = {};
}

bool MapPicture::Erase(const Box& view, uint64_t until)
{
    EndLight();
    const int left = static_cast<int>(view.left * m_Scale) / kTile;
    const int right = static_cast<int>(view.right * m_Scale) / kTile;
    const int top = static_cast<int>(view.top * m_Scale) / kTile;
    const int bottom = static_cast<int>(view.bottom * m_Scale) / kTile;
    for (size_t i = 0; i < m_TileCount; ++i)
    {
        const int x = m_Tiles[i].cell % m_Across;
        const int y = m_Tiles[i].cell / m_Across;
        if (!m_Tiles[i].isBack && x >= left && x <= right && y >= top && y <= bottom)
        {
            PutBack(i);
        }
    }
    for (size_t i = 0; i < m_TileCount; ++i)
    {
        if (!m_Tiles[i].isBack)
        {
            if (Deki::Time::GetTimeUs() >= until)
            {
                return false;
            }
            PutBack(i);
        }
    }
    for (size_t i = 0; i < m_TileCount; ++i)
    {
        m_IsKept[m_Tiles[i].cell] = 0;
    }
    m_TileCount = 0;
    m_Blocks.clear();
    m_IsStale = false;
    return true;
}
