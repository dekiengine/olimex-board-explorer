#include "map/Lz4.h"

#include <cstring>

size_t UnpackLz4(std::span<const uint8_t> packed, std::span<uint8_t> to)
{
    const uint8_t* from = packed.data();
    const uint8_t* const end = from + packed.size();
    uint8_t* const first = to.data();
    uint8_t* const last = first + to.size();
    uint8_t* out = first;
    // A length of 15 goes on in the bytes after it.
    auto more = [&from, end](size_t length)
    {
        for (uint8_t b = 255; length >= 15 && b == 255 && from < end;)
        {
            b = *from++;
            length += b;
        }
        return length;
    };
    while (from < end)
    {
        const uint8_t token = *from++;
        const size_t plain = more(token >> 4);
        if (plain > static_cast<size_t>(end - from) || plain > static_cast<size_t>(last - out))
        {
            return 0;
        }
        std::memcpy(out, from, plain);
        out += plain;
        from += plain;
        if (from == end)
        {
            break;
        }
        if (end - from < 2)
        {
            return 0;
        }
        const size_t back = from[0] | static_cast<size_t>(from[1]) << 8;
        from += 2;
        const size_t again = more(token & 15) + 4;
        if (back == 0 || back > static_cast<size_t>(out - first) || again > static_cast<size_t>(last - out))
        {
            return 0;
        }
        const uint8_t* source = out - back;
        if (back >= again)
        {
            std::memcpy(out, source, again);
            out += again;
        }
        else if (back == 1)
        {
            std::memset(out, *source, again);
            out += again;
        }
        else
        {
            for (size_t i = 0; i < again; ++i)
            {
                *out++ = *source++;
            }
        }
    }
    return static_cast<size_t>(out - first);
}
