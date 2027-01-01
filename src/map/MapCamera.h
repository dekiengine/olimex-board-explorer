#pragma once

#include "Geometry.h"
#include "map/MapView.h"

/// Where the map is going, and how it gets there: dragged, pushed, zoomed
/// around the pointer, or on its own to what was chosen.
class MapCamera
{
public:
    /// The part of the screen the map fills, in pixels.
    void SetArea(float width, float height);

    /// The place that goes to the middle.
    Point Goal() const { return m_Goal; }
    int Size() const { return m_Size; }
    float GoalScale() const { return kMapScales[static_cast<size_t>(m_Size)]; }
    /// The scale now.
    float Scale() const { return m_Scale; }

    /// To the whole board.
    void ShowWhole();
    /// To a box, near enough to see it well.
    void ShowBox(const Box& box);
    /// Zooms by `steps` sizes. `place`, which is at `screen` now, stays there.
    void Zoom(int steps, Point screen, Point place);
    /// The board was turned over: the same place stays in the middle.
    void TurnOver();
    /// Slides on at `speed` pixels a second, where that is not 0.
    void Push(Point speed);
    /// Ends a slide.
    void StopSliding() { m_Speed = {}; }
    /// Ends a slide, and lets go of what a zoom holds.
    void Stop();

    /// Each frame: the board goes with the pointer, which moved by `pixels`.
    /// Like Move, what comes back is the place in the middle then.
    Point Drag(Point pixels, float seconds);
    /// Each frame that it is not dragged. `middle` is where it was.
    Point Move(Point middle, float seconds);

private:
    /// Keeps the board on the screen; one smaller than that stays put.
    void KeepOnScreen();
    /// The middle that keeps the place held where it is on the screen.
    Point HeldMiddle(float scale) const;
    /// A step of the zoom. True when the scale changed.
    bool StepScale(float seconds);

    float m_AreaWidth = 0.0f;
    float m_AreaHeight = 0.0f;
    Point m_Goal = kMapMiddle;
    int m_Size = 0;
    float m_Scale = kMapScales[0];
    // In pixels a second.
    Point m_Speed;
    // While zooming, the place that stays where it is on the screen.
    bool m_IsHolding = false;
    Point m_HeldPlace;
    Point m_HeldScreen;
};
