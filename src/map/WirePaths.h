#pragma once

#include "Geometry.h"
#include "data/BoardData.h"

#include <cstdint>
#include <span>
#include <vector>

// The way light takes through the copper: from where it starts along the
// tracks, parting where they meet, and through the parts from wire to wire.

/// Where light starts: at the pads of a part, or at a place.
struct WireSource
{
    // Of kBoardParts, or -1.
    int part = -1;
    // In millimetres on the board. Of no matter when there is a part.
    Point place;
};

/// How light comes to a track, in millimetres.
struct WireEntry
{
    static constexpr float kNever = 1.0e9f;

    // How far it has come by then.
    float begin = kNever;
    // Where on the track, from its start. It goes both ways from there.
    float at = 0.0f;
};

/// The way through every track of `nets`, in their order.
std::vector<WireEntry> FollowNets(std::span<const uint16_t> nets, const WireSource& source);
/// The same for single tracks.
std::vector<WireEntry> FollowTracks(std::span<const uint16_t> tracks, const WireSource& source);

/// Goes on from the entries that are set to all the others. What no copper
/// joins to those (planes do, which are not in the tables) is reached straight
/// from `from`, where the light is at `since`.
void FollowCopper(std::span<const BoardTrack* const> tracks, Point from, float since, std::span<WireEntry> entries);
