#include "Selection.h"

#include "data/BoardData.h"
#include "data/Topics.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>

TEST(Selection, AnEmptyOneIsTheWholeBoard)
{
    EXPECT_TRUE(Selection().IsEmpty());
}

TEST(Selection, EveryTopicHasSomethingToLightAndToSay)
{
    for (size_t i = 0; i < kTopics.size(); ++i)
    {
        const Selection s = SelectTopic(static_cast<int>(i));
        EXPECT_EQ(s.topic, static_cast<int>(i));
        EXPECT_FALSE(s.nets.empty()) << kTopics[i].name;
        EXPECT_EQ(s.title, kTopics[i].title);
        EXPECT_FALSE(s.text.empty());
        EXPECT_EQ(s.items.size(), s.parts.size());
        // Each wire once.
        std::vector<uint16_t> nets = s.nets;
        std::ranges::sort(nets);
        EXPECT_TRUE(std::ranges::adjacent_find(nets) == nets.end()) << kTopics[i].name;
    }
}

TEST(Selection, ThePartATopicStartsWithComesFirst)
{
    const Selection s = SelectTopic(0);
    EXPECT_EQ(s.kind, Selection::Kind::Topic);
    EXPECT_EQ(kBoardParts[s.parts.front()].ref, "U1");
}

TEST(Selection, EveryPartIsToldAbout)
{
    for (size_t i = 0; i < kBoardParts.size(); ++i)
    {
        const Selection s = SelectPart(static_cast<int>(i), 3);
        EXPECT_EQ(s.part, static_cast<int>(i));
        EXPECT_EQ(s.topic, 3);
        EXPECT_EQ(s.isBack, kBoardParts[i].isBack);
        EXPECT_TRUE(s.facts.starts_with(kBoardParts[i].ref)) << s.facts;
        // Its name, and those of the parts to go on to: others, and each once.
        ASSERT_EQ(s.named.size(), 1 + s.items.size());
        std::vector<uint16_t> named = s.named;
        std::ranges::sort(named);
        EXPECT_TRUE(std::ranges::adjacent_find(named) == named.end()) << kBoardParts[i].ref;
    }
}

TEST(Selection, TheHdmiChipIsJoinedToTheProcessorAndTheConnector)
{
    const Selection s = SelectPart(FindPart("U12"));
    const auto isJoined = [&s](std::string_view title)
    {
        return std::ranges::any_of(s.items, [title](const Selection::Item& item)
                                   { return kBoardParts[item.part].title == title && item.note.contains("wire"); });
    };
    EXPECT_TRUE(isJoined("ESP32-P4"));
    EXPECT_TRUE(isJoined("HDMI"));
    EXPECT_EQ(s.topic, -1);
}

TEST(Selection, AWireNamesItsChipsBeforeItsResistors)
{
    const int net = FindNet("+3.3V");
    const Selection s = SelectNet(net);
    EXPECT_EQ(s.nets, std::vector<uint16_t>{ static_cast<uint16_t>(net) });
    EXPECT_FALSE(s.isBack.has_value());
    const auto isSmall = [](uint16_t part)
    { return kBoardParts[part].title.contains("resistor") || kBoardParts[part].title.contains("capacitor"); };
    EXPECT_TRUE(std::ranges::is_partitioned(s.parts, std::not_fn(isSmall)));
    EXPECT_TRUE(s.facts.starts_with("1 wire, ")) << s.facts;
}

TEST(Selection, TheGroundIsAllOfIt)
{
    const Selection s = SelectGround();
    EXPECT_EQ(s.kind, Selection::Kind::Ground);
    EXPECT_EQ(s.nets.front(), kBoardGround);
    EXPECT_EQ(s.nets.size(), kBoardNets.size() - static_cast<size_t>(kBoardGround));
    EXPECT_FALSE(s.isBack.has_value());
    // As a topic it is seen from the front.
    EXPECT_EQ(SelectGround(8).isBack, false);
}
