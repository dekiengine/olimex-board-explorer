#include "map/MapFile.h"

#include "map/Lz4.h"
#include "map/MapView.h"

#include <algorithm>
#include <cstring>

namespace
{
// "DMAP" and how many sizes there are; for each its width, its height, its
// first block and how many it has; then how many blocks there are in all, and
// for each where it is, how long and how long unpacked.
constexpr size_t kSizesAt = 8;
constexpr size_t kSizeBytes = 16;
constexpr size_t kBlockCountAt = kSizesAt + kMapSizes * kSizeBytes;
constexpr size_t kBlocksAt = kBlockCountAt + 4;
constexpr size_t kBlockBytes = 12;

uint32_t ReadWord(const uint8_t* from)
{
    uint32_t word;
    std::memcpy(&word, from, sizeof(word));
    return word;
}
}  // namespace

std::optional<MapFile> MapFile::Open(const uint8_t* data)
{
    if (!data || std::memcmp(data, "DMAP", 4) != 0 || ReadWord(data + 4) != kMapSizes)
    {
        return std::nullopt;
    }
    return MapFile(data);
}

const uint8_t* MapFile::Blocks() const
{
    return m_Data + kBlocksAt;
}

uint32_t MapFile::BlockCount() const
{
    return ReadWord(m_Data + kBlockCountAt);
}

MapFile::Dimensions MapFile::GetDimensions(int size) const
{
    const uint8_t* const head = m_Data + kSizesAt + static_cast<size_t>(size) * kSizeBytes;
    return { static_cast<int>(ReadWord(head)), static_cast<int>(ReadWord(head + 4)) };
}

bool MapFile::Unpack(int size, std::span<uint8_t> to) const
{
    const uint8_t* const head = m_Data + kSizesAt + static_cast<size_t>(size) * kSizeBytes;
    const uint32_t first = ReadWord(head + 8);
    const uint32_t end = std::min(first + ReadWord(head + 12), BlockCount());
    for (uint32_t i = first; i < end; ++i)
    {
        const uint8_t* const block = Blocks() + i * kBlockBytes;
        const size_t unpacked = ReadWord(block + 8);
        if (unpacked > to.size() ||
            UnpackLz4({ m_Data + ReadWord(block), ReadWord(block + 4) }, to.first(unpacked)) != unpacked)
        {
            return false;
        }
        to = to.subspan(unpacked);
    }
    return true;
}

void MapFile::ReadColours(std::span<uint32_t> to) const
{
    std::memcpy(to.data(), Blocks() + BlockCount() * kBlockBytes, to.size_bytes());
}
