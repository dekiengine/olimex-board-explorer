#pragma once

#include "Geometry.h"
#include "map/MapView.h"

#include <array>

/// The part of the screen the map fills, from the top left corner, and how it
/// uses it. In pixels.
struct MapFrame
{
    float width = 0.0f;
    float height = 0.0f;
    // Pixels a millimetre at each step of the zoom: the first shows the whole
    // board. Two fingers stop anywhere up to `closest`.
    std::array<float, kMapSizes> scales = kMapScales;
    float closest = kMapScales.back();
    // Room left below and above what is chosen; the buttons are there.
    float boxRoomDown = 170.0f;
    // How far up it sits, clear of them, and the whole board.
    float boxUp = 18.0f;
    float wholeUp = 34.0f;
    // How far past its upper and lower edge the board may be moved.
    float pastDown = 90.0f;
    // What is chosen fills the map, and not only at one of the steps.
    bool isFitted = false;

    bool operator==(const MapFrame&) const = default;
};

/// Where the map is going, and how it gets there: dragged, pushed, zoomed
/// around the pointer, or on its own to what was chosen.
class MapCamera
{
public:
    /// What was whole stays whole in another frame.
    void SetFrame(const MapFrame& frame);

    /// The place that goes to the middle.
    Point Goal() const { return m_Goal; }
    /// The step of the zoom it goes to, or is past.
    int Step() const;
    float GoalScale() const { return m_GoalScale; }
    /// How many times larger than the whole board that is.
    float Times() const { return m_GoalScale / m_Frame.scales.front(); }
    /// The scale now.
    float Scale() const { return m_Scale; }

    /// To the whole board.
    void ShowWhole();
    /// To a box, near enough to see it well.
    void ShowBox(const Box& box);
    /// Zooms by `steps`. `place`, which is at `screen` now, stays there.
    void Zoom(int steps, Point screen, Point place);
    /// The board was turned over: the same place stays in the middle.
    void TurnOver();
    /// Slides on at `speed` pixels a second, where that is not 0.
    void Push(Point speed);
    /// Ends a slide.
    void StopSliding() { m_Speed = {}; }
    /// Ends a slide, and lets go of what a zoom holds.
    void Stop();

    /// Two fingers touch the map, whose middle is at `middle` now.
    void Hold(Point middle);
    /// They move: from `from` to `to`, as the middle between them, and `times`
    /// farther apart. The map goes with them.
    void Pinch(float times, Point from, Point to);

    /// Each frame: the board goes with the pointer, which moved by `pixels`.
    /// Like Move, what comes back is the place in the middle then.
    Point Drag(Point pixels, float seconds);
    /// Each frame that it is not dragged. `middle` is where it was.
    Point Move(Point middle, float seconds);

private:
    bool IsWhole() const;
    /// Keeps the board on the screen; one smaller than that stays put.
    void KeepOnScreen();
    /// The middle that keeps the place held where it is on the screen.
    Point HeldMiddle(float scale) const;
    /// A step of the zoom. True when the scale changed.
    bool StepScale(float seconds);

    MapFrame m_Frame;
    Point m_Goal = kMapMiddle;
    float m_GoalScale = kMapScales[0];
    float m_Scale = kMapScales[0];
    // In pixels a second.
    Point m_Speed;
    // While zooming, the place that stays where it is on the screen.
    bool m_IsHolding = false;
    Point m_HeldPlace;
    Point m_HeldScreen;
};
