#include "map/WirePaths.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

namespace
{
std::vector<WireEntry> Follow(const std::vector<BoardTrack>& tracks, Point from)
{
    std::vector<const BoardTrack*> copper;
    for (const BoardTrack& track : tracks)
    {
        copper.push_back(&track);
    }
    std::vector<WireEntry> entries(tracks.size());
    FollowCopper(copper, from, 0.0f, entries);
    return entries;
}
}  // namespace

TEST(WirePaths, GoesAlongTheTracksAndParts)
{
    // Right 10 mm, then down 5 on the one hand and, from the middle, up 3.
    const auto entries = Follow({ { 0, 0, 1000, 0, 20, Layer::Top, false },
                                  { 1000, 500, 1000, 0, 20, Layer::Top, false },
                                  { 500, 0, 500, -300, 20, Layer::Top, false } },
                                { 0.0f, 0.0f });
    EXPECT_NEAR(entries[0].begin, 0.0f, 0.001f);
    EXPECT_NEAR(entries[1].begin, 10.0f, 0.001f);
    EXPECT_NEAR(entries[1].at, 5.0f, 0.001f);
    EXPECT_NEAR(entries[2].begin, 5.0f, 0.001f);
    EXPECT_NEAR(entries[2].at, 0.0f, 0.001f);
}

TEST(WirePaths, GoesBothWaysFromTheMiddle)
{
    const auto entries =
        Follow({ { 0, 0, 1000, 0, 20, Layer::Top, false }, { 0, 0, 0, 400, 20, Layer::Top, false } }, { 4.0f, 0.0f });
    EXPECT_NEAR(entries[0].at, 4.0f, 0.001f);
    EXPECT_NEAR(entries[1].begin, 4.0f, 0.001f);
}

TEST(WirePaths, ChangesLayersOnlyAtVias)
{
    const std::vector<BoardTrack> crossing = { { 0, 0, 1000, 0, 20, Layer::Top, false },
                                               { 1000, 0, 1000, 3000, 20, Layer::Bottom, false } };
    std::vector<BoardTrack> joined = crossing;
    joined.push_back({ 1000, 0, 1000, 0, 45, Layer::Through, false });
    EXPECT_NEAR(Follow(joined, { 0.0f, 0.0f })[1].begin, 10.0f, 0.3f);
    // Without the via only the straight way is left, at the nearest place.
    const auto entries = Follow(crossing, { 0.0f, 20.0f });
    EXPECT_NEAR(entries[1].begin, 10.0f, 0.001f);
    EXPECT_NEAR(entries[1].at, 20.0f, 0.001f);
}

TEST(WirePaths, ReachesAllOfEveryPartsWires)
{
    for (size_t part = 0; part < kBoardParts.size(); ++part)
    {
        const auto entries = FollowNets(kBoardParts[part].nets, { .part = static_cast<int>(part), .place = {} });
        size_t count = 0;
        for (const uint16_t net : kBoardParts[part].nets)
        {
            count += kBoardNets[net].tracks.size();
        }
        ASSERT_EQ(entries.size(), count);
        float first = WireEntry::kNever;
        for (const WireEntry& entry : entries)
        {
            EXPECT_LT(entry.begin, 400.0f) << kBoardParts[part].ref;
            first = std::min(first, entry.begin);
        }
        EXPECT_TRUE(entries.empty() || first < 3.0f) << kBoardParts[part].ref << " " << first;
    }
}

TEST(WirePaths, SignalsAreFollowedNotJumpedTo)
{
    // The processor's wires: each stretch but those at a pad starts where another one was.
    const auto& nets = kBoardParts[static_cast<size_t>(FindPart("U1"))].nets;
    const int part = FindPart("U1");
    ASSERT_GE(part, 0);
    const auto entries = FollowNets(nets, { .part = part, .place = {} });
    size_t i = 0;
    size_t jumps = 0;
    for (const uint16_t net : nets)
    {
        const auto tracks = kBoardNets[net].tracks;
        for (size_t t = 0; t < tracks.size(); ++t)
        {
            const float straight = tracks[t].DistanceTo(kBoardParts[static_cast<size_t>(part)].box.Middle());
            jumps += entries[i + t].begin > 0.0f && std::abs(entries[i + t].begin - straight) < 0.0001f;
        }
        i += tracks.size();
    }
    EXPECT_LT(jumps, entries.size() / 50) << entries.size();
}

TEST(WirePaths, ReachesTheGround)
{
    std::vector<uint16_t> nets;
    for (size_t net = static_cast<size_t>(kBoardGround); net < kBoardNets.size(); ++net)
    {
        nets.push_back(static_cast<uint16_t>(net));
    }
    for (const WireEntry& entry : FollowNets(nets, { .part = -1, .place = { 30.0f, 45.0f } }))
    {
        EXPECT_LT(entry.begin, 200.0f);
    }
}
