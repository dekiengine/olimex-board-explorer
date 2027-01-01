#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

/// What the explorer teaches: a part of the board's work at a time.
struct Topic
{
    std::string_view name;
    std::string_view title;
    std::string_view text;
    // Names on the board, the one the light starts from first. None: the
    // topic is the ground.
    std::array<std::string_view, 6> parts;
    // Seen from behind.
    bool isBack;
    // 0xRRGGBB.
    uint32_t colour;
    // Wires of its own, by name, besides those between its parts.
    std::array<std::string_view, 8> nets = {};
};

extern const std::string_view kGroundText;
extern const std::span<const Topic> kTopics;
