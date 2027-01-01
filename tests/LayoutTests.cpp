#include "Layout.h"
#include "data/BoardData.h"
#include "data/Topics.h"
#include "ui/CompactPanel.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace
{
// Screens in pixels, and how many of them a page's pixel has: phones upright
// with their browser's bars, and with none.
struct Screen
{
    int width;
    int height;
    float pagePixels;
};
constexpr Screen kPhones[] = {
    { 1170, 1992, 3.0f }, { 1170, 2532, 3.0f }, { 750, 1100, 2.0f }, { 640, 920, 2.0f },   { 1081, 1950, 2.625f },
    { 1290, 2220, 3.0f }, { 1080, 1740, 3.0f }, { 720, 1230, 2.0f }, { 1536, 2048, 2.0f }, { 400, 700, 1.0f },
};

/// The same ones, and each on its side.
std::vector<Screen> Small()
{
    std::vector<Screen> all(std::begin(kPhones), std::end(kPhones));
    for (const Screen& phone : kPhones)
    {
        // Less high than wide, by the browser's bars.
        all.push_back({ phone.height, phone.width * 9 / 10, phone.pagePixels });
    }
    std::erase_if(all, [](const Screen& s) { return !LayoutFor(s.width, s.height, s.pagePixels).IsCompact(); });
    return all;
}

std::string NameOf(const Screen& s)
{
    return std::to_string(s.width) + "x" + std::to_string(s.height);
}

void ExpectApart(const std::vector<Box>& boxes, const Box& inside)
{
    for (size_t i = 0; i < boxes.size(); ++i)
    {
        const Box& box = boxes[i];
        EXPECT_GT(box.Width(), 0.0f) << i;
        EXPECT_GT(box.Height(), 0.0f) << i;
        EXPECT_TRUE(box.left >= inside.left && box.right <= inside.right && box.top >= inside.top &&
                    box.bottom <= inside.bottom)
            << i << " is out";
        for (size_t k = i + 1; k < boxes.size(); ++k)
        {
            EXPECT_FALSE(box.Overlaps(boxes[k])) << i << " and " << k;
        }
    }
}

std::vector<Selection> EverySelection()
{
    std::vector<Selection> all;
    for (size_t i = 0; i < kTopics.size(); ++i)
    {
        all.push_back(SelectTopic(static_cast<int>(i)));
    }
    for (size_t i = 0; i < kBoardParts.size(); ++i)
    {
        all.push_back(SelectPart(static_cast<int>(i)));
    }
    for (int i = 0; i < kBoardGround; ++i)
    {
        all.push_back(SelectNet(i));
    }
    return all;
}
}  // namespace

TEST(Layout, TheScenesOwnScreenIsAsTheSceneHasIt)
{
    const Layout layout = LayoutFor(1280, 720, 1.0f);
    EXPECT_EQ(layout.kind, Layout::Kind::Wide);
    EXPECT_EQ(layout.density, 1.0f);
    EXPECT_EQ(layout.width, 1280.0f);
    EXPECT_EQ(layout.height, 720.0f);
    EXPECT_EQ(layout.panel.left, 860.0f);
    EXPECT_EQ(layout.map, (MapFrame{ .width = 860.0f, .height = 720.0f }));
}

TEST(Layout, ALargerScreenHasMoreOfTheMap)
{
    const Layout twice = LayoutFor(2560, 1440, 1.0f);
    EXPECT_EQ(twice.density, 2.0f);
    EXPECT_EQ(twice.map, LayoutFor(1280, 720, 1.0f).map);
    const Layout wider = LayoutFor(1720, 1440, 1.0f);
    EXPECT_EQ(wider.kind, Layout::Kind::Wide);
    EXPECT_EQ(wider.map.width, 1300.0f);
    EXPECT_GT(wider.map.scales[0], kMapScales[0]);
    // The whole board fills the map, clear of the buttons.
    for (const Layout& layout : { LayoutFor(1920, 950, 1.0f), LayoutFor(2560, 1300, 1.0f), LayoutFor(1366, 768, 1.0f) })
    {
        const float across = layout.map.width - kMapWidth * layout.map.scales[0];
        const float down = layout.map.height - kMapHeight * layout.map.scales[0];
        EXPECT_GE(across, 13.9f);
        EXPECT_GE(down * 0.5f + layout.map.wholeUp, 66.0f);
        EXPECT_TRUE(across < 15.0f || down < 81.0f);
    }
}

TEST(Layout, APhoneHasThePanelUnderTheMapOrBesideIt)
{
    EXPECT_EQ(LayoutFor(1170, 1992, 3.0f).kind, Layout::Kind::Tall);
    EXPECT_EQ(LayoutFor(2532, 1020, 3.0f).kind, Layout::Kind::Low);
    EXPECT_EQ(LayoutFor(1170, 1992, 3.0f).density, 3.0f);
}

TEST(Layout, TheWholeBoardFitsOnEveryPhone)
{
    for (const Screen& screen : Small())
    {
        SCOPED_TRACE(NameOf(screen));
        const Layout layout = LayoutFor(screen.width, screen.height, screen.pagePixels);
        EXPECT_GE(layout.width, 356.0f);
        EXPECT_GE(layout.height, 350.0f);
        EXPECT_LE(kMapWidth * layout.map.scales[0], layout.map.width + 0.01f);
        EXPECT_LE(kMapHeight * layout.map.scales[0], layout.map.height);
        EXPECT_GT(layout.map.scales[0], 2.5f);
        EXPECT_LT(layout.map.scales[2], layout.map.closest);
    }
}

TEST(CompactPanel, NothingIsOverAnythingElse)
{
    for (const Screen& screen : Small())
    {
        SCOPED_TRACE(NameOf(screen));
        const Layout layout = LayoutFor(screen.width, screen.height, screen.pagePixels);
        const CompactPanel panel = CompactPanelFor(layout);
        std::vector<Box> list = { panel.brand, panel.hint };
        list.insert(list.end(), panel.topics.begin(), panel.topics.end());
        for (const Box& topic : panel.topics)
        {
            EXPECT_GE(topic.Height(), 27.0f);
        }
        if (panel.hasFoot)
        {
            list.push_back(panel.foot);
        }
        ExpectApart(list, layout.panel);
        ExpectApart({ panel.mark, panel.title, panel.back }, layout.panel);
        std::vector<Box> buttons = { panel.farther, panel.zoomText, panel.nearer };
        buttons.insert(buttons.end(), panel.sides.begin(), panel.sides.end());
        buttons.insert(buttons.end(), panel.layers.begin(), panel.layers.end());
        ExpectApart(buttons, { 0.0f, 0.0f, layout.map.width, layout.map.height });
    }
}

TEST(CompactPanel, WhatIsSaidAndItsPartsFit)
{
    const std::vector<Selection> selections = EverySelection();
    for (const Screen& screen : Small())
    {
        SCOPED_TRACE(NameOf(screen));
        const Layout layout = LayoutFor(screen.width, screen.height, screen.pagePixels);
        for (const Selection& selection : selections)
        {
            SCOPED_TRACE(selection.title);
            const CompactDetail detail = CompactDetailFor(layout, selection);
            std::vector<Box> all = { detail.text };
            all.insert(all.end(), detail.items.begin(), detail.items.end());
            if (detail.hasFacts)
            {
                all.push_back(detail.facts);
            }
            ExpectApart(all, layout.panel);
            EXPECT_EQ(detail.items.size(), std::min<size_t>(selection.items.size(), kPanelItems));
        }
    }
}
