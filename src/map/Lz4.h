#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

/// Unpacks one LZ4 block into `to`. How many bytes came out, or 0 for a
/// damaged one.
size_t UnpackLz4(std::span<const uint8_t> packed, std::span<uint8_t> to);
