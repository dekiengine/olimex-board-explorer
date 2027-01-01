#include "map/MapView.h"

#include <gtest/gtest.h>

namespace
{
constexpr LayerShares kEveryLayer = { 1.0f, 1.0f, 1.0f, 1.0f };

MapView ViewOf(Side side, float scale = kMapScales[1])
{
    MapView view;
    view.side = side;
    view.scale = scale;
    view.areaWidth = 860.0f;
    view.areaHeight = 720.0f;
    return view;
}

/// Looks at a part, and says where its middle is then.
Point LookAt(MapView& view, const BoardPart& part)
{
    view.middle = view.BoxOf(part).Middle();
    return view.ToScreen(view.middle);
}
}  // namespace

TEST(MapView, GoesToTheScreenAndBack)
{
    for (const Side side : { Side::Front, Side::Back, Side::Copper })
    {
        MapView view = ViewOf(side);
        view.middle = { 30.0f, 20.0f };
        const Point place = { 41.0f, 17.0f };
        const Point back = view.FromScreen(view.ToScreen(place));
        EXPECT_NEAR(back.x, place.x, 0.001f);
        EXPECT_NEAR(back.y, place.y, 0.001f);
        const Point board = view.ToBoard(view.FromBoard({ 12.0f, 34.0f }));
        EXPECT_NEAR(board.x, 12.0f, 0.001f);
        EXPECT_NEAR(board.y, 34.0f, 0.001f);
    }
}

TEST(MapView, TheBackIsTurnedOver)
{
    const Point board = { 10.0f, 20.0f };
    const Point front = ViewOf(Side::Front).FromBoard(board);
    const Point back = ViewOf(Side::Back).FromBoard(board);
    EXPECT_FLOAT_EQ(front.x + back.x, kMapWidth);
    EXPECT_FLOAT_EQ(front.y, back.y);
}

TEST(MapView, FindsThePartUnderThePointer)
{
    const int chip = FindPart("U1");
    const BoardPart& part = kBoardParts[static_cast<size_t>(chip)];
    MapView front = ViewOf(Side::Front);
    EXPECT_EQ(front.PartAt(LookAt(front, part)), chip);
    // It is not on the back, and the copper has none.
    MapView back = ViewOf(Side::Back);
    EXPECT_NE(back.PartAt(LookAt(back, part)), chip);
    MapView copper = ViewOf(Side::Copper);
    EXPECT_EQ(copper.PartAt(LookAt(copper, part)), -1);
}

TEST(MapView, FindsTheWireUnderThePointerOnLayersThatShow)
{
    // The middle of a long track on the top.
    for (size_t i = 0; i < kBoardNets.size(); ++i)
    {
        for (const BoardTrack& track : kBoardNets[i].tracks)
        {
            if (track.layer != Layer::Top || track.Length() < 5.0f)
            {
                continue;
            }
            MapView view = ViewOf(Side::Copper);
            view.middle =
                view.FromBoard({ (track.Start().x + track.End().x) * 0.5f, (track.Start().y + track.End().y) * 0.5f });
            const Point screen = view.ToScreen(view.middle);
            LayerShares onlyTop = {};
            onlyTop[static_cast<size_t>(Layer::Top)] = 1.0f;
            EXPECT_EQ(view.NetAt(screen, onlyTop), static_cast<int>(i));
            EXPECT_GE(view.NetAt(screen, kEveryLayer), 0);
            EXPECT_TRUE(view.Reaches(track));
            return;
        }
    }
    FAIL() << "no long track on the top";
}

TEST(MapView, PicksThePictureForAScale)
{
    EXPECT_EQ(MapSizeFor(5.0f), 0);
    EXPECT_EQ(MapSizeFor(kMapScales[0]), 0);
    EXPECT_EQ(MapSizeFor(kMapScales[1]), 1);
    EXPECT_EQ(MapSizeFor(kMapScales[2]), 2);
    EXPECT_EQ(MapSizeFor(100.0f), 2);
}

TEST(MapView, AFingerFindsThePartNearIt)
{
    MapView view = ViewOf(Side::Front, 4.0f);
    const int part = FindPart("U1");
    const Box box = view.BoxOf(kBoardParts[static_cast<size_t>(part)]);
    view.middle = box.Middle();
    // Every part is its own nearest in its middle, reach or not.
    EXPECT_EQ(view.PartAt(view.ToScreen(box.Middle()), 12.0f), part);
    // Above the board there is nothing for a mouse, and its edge for a finger.
    const Point above = view.ToScreen({ 45.0f, -50.0f });
    EXPECT_EQ(view.PartAt(above), -1);
    EXPECT_EQ(view.PartAt(above, 12.0f), -1);
    EXPECT_GE(view.PartAt(above, 1000.0f), 0);
}
