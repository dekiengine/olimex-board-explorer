// The data made by tools/nets.py, and what is asked of it.
#include "data/BoardData.h"
#include "data/Topics.h"

#include <gtest/gtest.h>

#include <algorithm>

TEST(BoardData, EveryListStaysInsideTheData)
{
    for (const BoardNet& net : kBoardNets)
    {
        EXPECT_FALSE(net.tracks.empty()) << net.name;
        EXPECT_TRUE(std::ranges::all_of(net.parts, [](uint16_t p) { return p < kBoardParts.size(); })) << net.name;
    }
    for (const BoardPart& part : kBoardParts)
    {
        EXPECT_TRUE(std::ranges::all_of(part.nets, [](uint16_t n) { return n < kBoardNets.size(); })) << part.ref;
        EXPECT_TRUE(std::ranges::all_of(part.neighbours, [](uint16_t p) { return p < kBoardParts.size(); }))
            << part.ref;
        EXPECT_TRUE(std::ranges::all_of(part.groundTracks, [](uint16_t t) { return t < kBoardTracks.size(); }))
            << part.ref;
    }
}

TEST(BoardData, PartsLieOnTheBoard)
{
    // Connectors reach a little past its edge.
    constexpr float kPast = 6.0f;
    for (const BoardPart& part : kBoardParts)
    {
        EXPECT_LT(part.box.left, part.box.right) << part.ref;
        EXPECT_LT(part.box.top, part.box.bottom) << part.ref;
        EXPECT_TRUE(part.box.left > -kPast && part.box.right < kBoardWidth + kPast) << part.ref;
        EXPECT_TRUE(part.box.top > -kPast && part.box.bottom < kBoardHeight + kPast) << part.ref;
    }
}

TEST(BoardData, TheGroundIsTheLastNets)
{
    ASSERT_LT(kBoardGround, static_cast<int>(kBoardNets.size()));
    EXPECT_TRUE(kBoardNets[static_cast<size_t>(kBoardGround)].name.starts_with("GND"));
    EXPECT_TRUE(kBoardNets.back().name.starts_with("GND"));
}

TEST(BoardData, FindsPartsAndNetsByName)
{
    const int part = FindPart("U1");
    ASSERT_GE(part, 0);
    EXPECT_EQ(kBoardParts[static_cast<size_t>(part)].title, "ESP32-P4");
    EXPECT_EQ(FindPart("U999"), -1);
    EXPECT_EQ(FindPart(""), -1);
    EXPECT_GE(FindNet("+3.3V"), 0);
    EXPECT_EQ(FindNet("no such net"), -1);
}

TEST(BoardData, EveryNameInATopicIsOnTheBoard)
{
    for (const Topic& topic : kTopics)
    {
        for (const std::string_view part : topic.parts)
        {
            EXPECT_TRUE(part.empty() || FindPart(part) >= 0) << topic.name << ": " << part;
        }
        for (const std::string_view net : topic.nets)
        {
            EXPECT_TRUE(net.empty() || FindNet(net) >= 0) << topic.name << ": " << net;
        }
    }
}

TEST(BoardTrack, MeasuresLengthAndDistance)
{
    // 10 mm to the right from (1, 1).
    const BoardTrack track = { 100, 100, 1100, 100, 20, Layer::Top, false };
    EXPECT_FLOAT_EQ(track.Length(), 10.0f);
    EXPECT_FLOAT_EQ(track.DistanceTo({ 5.0f, 3.0f }), 2.0f);
    // Past its end: to the end itself.
    EXPECT_FLOAT_EQ(track.DistanceTo({ 14.0f, 5.0f }), 5.0f);
}

TEST(BoardTrack, AViaIsAPoint)
{
    const BoardTrack via = { 100, 100, 100, 100, 50, Layer::Through, false };
    EXPECT_FLOAT_EQ(via.Length(), 0.0f);
    EXPECT_FLOAT_EQ(via.DistanceTo({ 4.0f, 5.0f }), 5.0f);
}
