#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/// What is chosen: what of the board is lit for it, and what the panel says.
/// An empty one is the whole board.
struct Selection
{
    enum class Kind : uint8_t
    {
        None,
        Topic,
        Part,
        Net,
        // Every place that is ground.
        Ground,
    };
    // A part to go on to, as a button of the panel.
    struct Item
    {
        uint16_t part;
        std::string note;
    };

    Kind kind = Kind::None;
    // Also for a part or the ground reached from a topic; else -1.
    int topic = -1;
    // Of a part.
    int part = -1;
    // Seen from behind. Nothing when it does not matter.
    std::optional<bool> isBack;

    std::vector<uint16_t> nets;
    // The tracks of the ground at its parts.
    std::vector<uint16_t> groundTracks;
    // The parts it is about: the view goes to them.
    std::vector<uint16_t> parts;
    // Those with a name on the map, which stay bright: `parts` and what they
    // are joined to.
    std::vector<uint16_t> named;

    std::string title;
    std::string text;
    std::string facts;
    // 0xRRGGBB.
    uint32_t colour = 0;
    std::vector<Item> items;

    bool IsEmpty() const { return kind == Kind::None; }
};

Selection SelectTopic(int topic);
/// `topic`: the one it was reached from, or -1.
Selection SelectPart(int part, int topic = -1);
Selection SelectNet(int net);
/// `topic`: the one that is the ground, or -1.
Selection SelectGround(int topic = -1);
