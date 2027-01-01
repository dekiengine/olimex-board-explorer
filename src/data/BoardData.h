#pragma once

#include "Geometry.h"

#include <cstdint>
#include <span>
#include <string_view>

// The board's parts and wires, made by tools/nets.py from Olimex's own design
// files (BoardWires.cpp). Parts, tracks and nets are named by their place in
// the lists below.

constexpr float kBoardWidth = 60.0f;
constexpr float kBoardHeight = 90.0f;

/// The board's layers of copper, from the top down.
enum class Layer : uint8_t
{
    Top,
    Power,
    Ground,
    Bottom,
    // A via or a pad that goes through all of them.
    Through,
};
constexpr int kCopperLayers = 4;

/// A track, a via or a pad, as a line with round ends: hundredths of a
/// millimetre from the board's top left corner, y down.
struct BoardTrack
{
    int16_t x0, y0, x1, y1;
    int16_t width;
    Layer layer;
    // A pad with corners: its ends are square.
    bool isSquare;

    Point Start() const { return { x0 * 0.01f, y0 * 0.01f }; }
    Point End() const { return { x1 * 0.01f, y1 * 0.01f }; }
    /// In millimetres.
    float Length() const;
    /// How far `p`, in millimetres, is from its middle line.
    float DistanceTo(Point p) const;
};

/// Everything joined by one run of copper.
struct BoardNet
{
    std::string_view name;
    std::span<const BoardTrack> tracks;
    std::span<const uint16_t> parts;
};

struct BoardPart
{
    // Its name on the board.
    std::string_view ref;
    // What it is, and what it does.
    std::string_view title;
    std::string_view does;
    // One line for each part it is joined to: "HDMI, 12 wires".
    std::string_view joined;
    std::string_view power;
    // Under the board.
    bool isBack;
    // In millimetres from the board's top left corner, y down.
    Box box;
    std::span<const uint16_t> nets;
    // The parts on its wires, itself among them.
    std::span<const uint16_t> neighbours;
    // The tracks of its pins on the ground, and what runs from them.
    std::span<const uint16_t> groundTracks;
};

extern const std::span<const BoardTrack> kBoardTracks;
extern const std::span<const BoardNet> kBoardNets;
extern const std::span<const BoardPart> kBoardParts;
// The first of the ground's nets, which are the last ones.
extern const int kBoardGround;

/// The part with this name on the board, or -1.
int FindPart(std::string_view ref);
/// The net with this name, or -1.
int FindNet(std::string_view name);
