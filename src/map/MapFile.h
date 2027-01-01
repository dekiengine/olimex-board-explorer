#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

/// A side's pictures as tools/map.py packs them: one for each size, in LZ4
/// blocks, and after them the colours.
class MapFile
{
public:
    struct Dimensions
    {
        int width = 0;
        int height = 0;
    };

    /// Nothing when `data` is not such a file. It keeps pointing at `data`.
    static std::optional<MapFile> Open(const uint8_t* data);

    Dimensions GetDimensions(int size) const;
    /// Unpacks the picture of a size. False when the file is damaged.
    bool Unpack(int size, std::span<uint8_t> to) const;
    /// Copies the colours, 0xBBGGRR each.
    void ReadColours(std::span<uint32_t> to) const;

private:
    explicit MapFile(const uint8_t* data)
        : m_Data(data)
    {
    }
    const uint8_t* Blocks() const;
    uint32_t BlockCount() const;

    const uint8_t* m_Data;
};
