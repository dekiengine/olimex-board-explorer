#include "map/MapPicture.h"

#include <deki/Time.h>
#include <deki/providers/Memory.h>

#include <cmath>
#include <cstring>
#include <memory>
#include <utility>

namespace
{
void SwapPixels(uint8_t* a, uint8_t* b, int count)
{
    // Four at a time where both start alike: memory is slow to reach.
    const auto offset = [](const uint8_t* p) { return reinterpret_cast<uintptr_t>(p) % 4; };
    if (offset(a) == offset(b))
    {
        for (; count > 0 && offset(a) != 0; --count)
        {
            std::swap(*a++, *b++);
        }
        for (; count >= 4; count -= 4, a += 4, b += 4)
        {
            uint32_t mine, theirs;
            std::memcpy(&mine, std::assume_aligned<4>(a), 4);
            std::memcpy(&theirs, std::assume_aligned<4>(b), 4);
            std::memcpy(std::assume_aligned<4>(b), &mine, 4);
            std::memcpy(std::assume_aligned<4>(a), &theirs, 4);
        }
    }
    for (; count > 0; --count)
    {
        std::swap(*a++, *b++);
    }
}

// Pixels of a row, from the first up to the last.
struct Span
{
    int from = 0;
    int to = 0;
};
}  // namespace

bool MapPicture::Allocate(int width, int height, float scale)
{
    m_Width = width;
    m_Height = height;
    m_Scale = scale;
    m_Across = (width + kTile - 1) / kTile;
    const size_t cells = static_cast<size_t>(m_Across) * ((height + kTile - 1) / kTile);
    if (!m_Pixels.Allocate(static_cast<size_t>(width) * height, Deki::Memory::External) ||
        !m_TileAt.Allocate(cells, Deki::Memory::External) || !m_Tiles.Allocate(cells, Deki::Memory::External))
    {
        return false;
    }
    std::ranges::fill(m_TileAt, uint16_t{ 0 });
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

size_t MapPicture::TakeTile(int cell)
{
    if (m_TileCount == m_Blocks.size() * kTilesInBlock)
    {
        Deki::Buffer<uint8_t> block;
        if (!block.Allocate(kTilesInBlock * kTileBytes, Deki::Memory::External))
        {
            return 0;
        }
        m_Blocks.push_back(std::move(block));
    }
    const size_t index = m_TileCount++;
    Tile& tile = m_Tiles[index];
    tile = { static_cast<uint16_t>(cell), m_Reach == kAll ? kAll : uint16_t{ 0 } };
    uint8_t* to = BytesOf(index);
    const uint8_t* from = PixelsOf(tile);
    for (int row = RowsOf(tile); row > 0; --row, to += kTile, from += m_Width)
    {
        std::memcpy(to, from, kTile);
    }
    m_TileAt[static_cast<size_t>(cell)] = static_cast<uint16_t>(index + 1);
    return index + 1;
}

void MapPicture::StartLight(Point place)
{
    m_From = { place.x * m_Scale, place.y * m_Scale };
}

void MapPicture::EndLight()
{
    m_IsStale = m_TileCount > 0;
    m_Painted = 0;
    m_IsLit = false;
    m_Reach = 0;
}

bool MapPicture::Erase(const Box& view, uint64_t until)
{
    EndLight();
    m_IsStale = !Reveal(0, view, until);
    if (m_IsStale)
    {
        return false;
    }
    for (size_t i = 0; i < m_TileCount; ++i)
    {
        m_TileAt[m_Tiles[i].cell] = 0;
    }
    m_TileCount = 0;
    m_Blocks.clear();
    return true;
}

bool MapPicture::Reveal(uint16_t reach, const Box& view, uint64_t until)
{
    m_Reach = reach;
    const int left = static_cast<int>(view.left * m_Scale) / kTile;
    const int right = static_cast<int>(view.right * m_Scale) / kTile;
    const int top = static_cast<int>(view.top * m_Scale) / kTile;
    const int bottom = static_cast<int>(view.bottom * m_Scale) / kTile;
    for (size_t i = 0; i < m_TileCount; ++i)
    {
        const int x = m_Tiles[i].cell % m_Across;
        const int y = m_Tiles[i].cell / m_Across;
        if (m_Tiles[i].reach != reach && x >= left && x <= right && y >= top && y <= bottom)
        {
            RevealTile(i, reach);
        }
    }
    for (size_t i = 0; i < m_TileCount; ++i)
    {
        if (m_Tiles[i].reach != reach)
        {
            if (Deki::Time::GetTimeUs() >= until)
            {
                return false;
            }
            RevealTile(i, reach);
        }
    }
    return true;
}

void MapPicture::RevealTile(size_t index, uint16_t reach)
{
    Tile& tile = m_Tiles[index];
    // What is between the two distances changes places.
    const uint16_t inner = std::min(tile.reach, reach);
    const uint16_t outer = std::max(tile.reach, reach);
    tile.reach = reach;

    // The nearest and the farthest the tile comes to where the light starts.
    constexpr float kHalf = kTile * 0.71f + 1.0f;
    const float dx = (tile.cell % m_Across + 0.5f) * kTile - m_From.x;
    const float dy = (tile.cell / m_Across + 0.5f) * kTile - m_From.y;
    const float middle = std::sqrt(dx * dx + dy * dy);
    const float nearest = middle - kHalf;
    const float farthest = middle + kHalf;
    if ((outer != kAll && nearest > outer) || (inner != 0 && farthest < inner))
    {
        return;
    }
    if ((outer == kAll || farthest < outer) && (inner == 0 || nearest > inner))
    {
        SwapTile(index);
    }
    else
    {
        SwapRing(index, inner, outer);
    }
}

void MapPicture::SwapTile(size_t index)
{
    const Tile& tile = m_Tiles[index];
    uint8_t* a = BytesOf(index);
    uint8_t* b = PixelsOf(tile);
    for (int row = RowsOf(tile); row > 0; --row, a += kTile, b += m_Width)
    {
        // A whole row at a time: memory is slow to reach.
        uint32_t mine[kTile / 4], theirs[kTile / 4];
        std::memcpy(mine, a, kTile);
        std::memcpy(theirs, b, kTile);
        std::memcpy(b, mine, kTile);
        std::memcpy(a, theirs, kTile);
    }
}

void MapPicture::SwapRing(size_t index, uint16_t inner, uint16_t outer)
{
    const Tile& tile = m_Tiles[index];
    const int left = tile.cell % m_Across * kTile;
    const int top = tile.cell / m_Across * kTile;
    const int rows = RowsOf(tile);
    uint8_t* a = BytesOf(index);
    uint8_t* b = PixelsOf(tile);
    for (int row = 0; row < rows; ++row, a += kTile, b += m_Width)
    {
        // What of this row is within a distance, in the tile's own pixels.
        const float away = top + row + 0.5f - m_From.y;
        const auto within = [&](uint16_t radius) -> Span
        {
            if (radius == kAll)
            {
                return { 0, kTile };
            }
            const float square = static_cast<float>(radius) * radius - away * away;
            if (square <= 0.0f)
            {
                return {};
            }
            const float half = std::sqrt(square);
            const float at = m_From.x - left - 0.5f;
            const int from = std::clamp(static_cast<int>(std::ceil(at - half)), 0, kTile);
            return { from, std::clamp(static_cast<int>(std::ceil(at + half)), from, kTile) };
        };
        const Span whole = within(outer);
        Span hole = within(inner);
        if (hole.from == hole.to)
        {
            hole = { whole.to, whole.to };
        }
        SwapPixels(a + whole.from, b + whole.from, hole.from - whole.from);
        SwapPixels(a + hole.to, b + hole.to, whole.to - hole.to);
    }
}
