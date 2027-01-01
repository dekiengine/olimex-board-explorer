#include "map/MapCamera.h"

#include <gtest/gtest.h>

namespace
{
constexpr float kFrame = 1.0f / 60.0f;

MapCamera Camera()
{
    MapCamera camera;
    camera.SetFrame({ .width = 860.0f, .height = 720.0f });
    return camera;
}

/// Lets it go on for a while, from `middle`.
Point Settle(MapCamera& camera, Point middle, int frames = 240)
{
    for (int i = 0; i < frames; ++i)
    {
        middle = camera.Move(middle, kFrame);
    }
    return middle;
}
}  // namespace

TEST(MapCamera, StartsAtTheWholeBoard)
{
    const MapCamera camera = Camera();
    EXPECT_EQ(camera.Step(), 0);
    EXPECT_FLOAT_EQ(camera.Goal().x, kMapMiddle.x);
}

TEST(MapCamera, GoesToASmallBoxUpClose)
{
    MapCamera camera = Camera();
    camera.ShowBox({ 40.0f, 30.0f, 44.0f, 34.0f });
    EXPECT_EQ(camera.Step(), kMapSizes - 1);
    const Point middle = Settle(camera, kMapMiddle);
    EXPECT_FLOAT_EQ(camera.Scale(), kMapScales[2]);
    EXPECT_FLOAT_EQ(middle.x, 42.0f);
    EXPECT_EQ(middle, camera.Goal());
}

TEST(MapCamera, ShowsALargeBoxWhole)
{
    MapCamera camera = Camera();
    camera.ShowBox({ 2.0f, 2.0f, 92.0f, 62.0f });
    EXPECT_EQ(camera.Step(), 0);
}

TEST(MapCamera, ZoomingKeepsThePlaceUnderThePointer)
{
    MapCamera camera = Camera();
    camera.ShowBox({ 40.0f, 28.0f, 52.0f, 36.0f });
    Point middle = Settle(camera, kMapMiddle);
    camera.Zoom(-1, { 500.0f, 400.0f }, { 48.0f, 33.0f });
    MapView view;
    view.areaWidth = 860.0f;
    view.areaHeight = 720.0f;
    for (int i = 0; i < 120; ++i)
    {
        view.middle = middle = camera.Move(middle, kFrame);
        view.scale = camera.Scale();
        const Point place = view.FromScreen({ 500.0f, 400.0f });
        ASSERT_NEAR(place.x, 48.0f, 0.1f) << "frame " << i;
        ASSERT_NEAR(place.y, 33.0f, 0.1f) << "frame " << i;
    }
}

TEST(MapCamera, StopsAtTheLastSize)
{
    MapCamera camera = Camera();
    for (int i = 0; i < 9; ++i)
    {
        camera.Zoom(1, { 430.0f, 360.0f }, kMapMiddle);
    }
    EXPECT_EQ(camera.Step(), kMapSizes - 1);
    camera.Zoom(-9, { 430.0f, 360.0f }, kMapMiddle);
    EXPECT_EQ(camera.Step(), 0);
}

TEST(MapCamera, SlidesOnWhenLetGoAndStaysOnTheBoard)
{
    MapCamera camera = Camera();
    camera.Zoom(2, { 430.0f, 360.0f }, kMapMiddle);
    Point middle = Settle(camera, kMapMiddle);
    for (int i = 0; i < 10; ++i)
    {
        middle = camera.Drag({ -12.0f, 0.0f }, kFrame);
    }
    const float letGo = middle.x;
    middle = Settle(camera, middle);
    EXPECT_GT(middle.x, letGo);
    // A very hard push ends at the board's edge.
    camera.Push({ -90000.0f, 0.0f });
    middle = Settle(camera, middle);
    EXPECT_LE(middle.x, kMapWidth);
    EXPECT_GT(middle.x, kMapWidth * 0.7f);
}

TEST(MapCamera, KeepsThePlaceWhenTheBoardTurnsOver)
{
    MapCamera camera = Camera();
    camera.ShowBox({ 30.0f, 30.0f, 34.0f, 34.0f });
    camera.TurnOver();
    EXPECT_FLOAT_EQ(camera.Goal().x, kMapWidth - 32.0f);
}

TEST(MapCamera, TwoFingersKeepThePlaceBetweenThem)
{
    MapCamera camera = Camera();
    camera.Zoom(1, { 430.0f, 360.0f }, kMapMiddle);
    camera.Hold(Settle(camera, kMapMiddle));
    MapView view;
    view.areaWidth = 860.0f;
    view.areaHeight = 720.0f;
    view.middle = camera.Goal();
    view.scale = camera.Scale();
    const Point place = view.FromScreen({ 500.0f, 400.0f });
    camera.Pinch(1.2f, { 500.0f, 400.0f }, { 480.0f, 390.0f });
    view.middle = camera.Goal();
    view.scale = camera.Scale();
    EXPECT_FLOAT_EQ(view.scale, kMapScales[1] * 1.2f);
    EXPECT_NEAR(view.FromScreen({ 480.0f, 390.0f }).x, place.x, 0.01f);
    EXPECT_NEAR(view.FromScreen({ 480.0f, 390.0f }).y, place.y, 0.01f);
    // Neither endless nor smaller than the whole board.
    camera.Pinch(100.0f, { 430.0f, 360.0f }, { 430.0f, 360.0f });
    EXPECT_FLOAT_EQ(camera.Scale(), kMapScales[2]);
    camera.Pinch(0.001f, { 430.0f, 360.0f }, { 430.0f, 360.0f });
    EXPECT_FLOAT_EQ(camera.Scale(), kMapScales[0]);
}

TEST(MapCamera, ButtonsGoToTheNextStepFromBetweenTwo)
{
    MapCamera camera = Camera();
    const Point middle = { 430.0f, 360.0f };
    camera.Hold(kMapMiddle);
    camera.Pinch(2.0f, middle, middle);
    camera.Zoom(1, middle, kMapMiddle);
    EXPECT_FLOAT_EQ(camera.GoalScale(), kMapScales[2]);
    camera.ShowWhole();
    Settle(camera, kMapMiddle);
    camera.Hold(kMapMiddle);
    camera.Pinch(2.0f, middle, middle);
    camera.Zoom(-1, middle, kMapMiddle);
    EXPECT_FLOAT_EQ(camera.GoalScale(), kMapScales[1]);
}

TEST(MapCamera, TheWholeBoardStaysWholeInAnotherFrame)
{
    MapCamera camera = Camera();
    camera.SetFrame({ .width = 390.0f, .height = 400.0f, .scales = { 4.0f, 8.0f, 16.0f }, .closest = 25.0f });
    EXPECT_FLOAT_EQ(camera.Scale(), 4.0f);
    EXPECT_FLOAT_EQ(camera.Times(), 1.0f);
}
