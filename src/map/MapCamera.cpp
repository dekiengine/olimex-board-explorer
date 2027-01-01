#include "map/MapCamera.h"

#include "Easing.h"

#include <algorithm>
#include <cmath>

namespace
{
// Room left around what is chosen, in pixels; below it are the buttons.
constexpr float kRoomAcross = 60.0f;
constexpr float kRoomDown = 170.0f;
// How far up it sits, clear of them, and the whole board.
constexpr float kBoxUp = 18.0f;
constexpr float kWholeUp = 34.0f;
// How far past its edges the board may be moved, in pixels.
constexpr float kPastAcross = 20.0f;
constexpr float kPastDown = 90.0f;

/// The nearest to `at` that keeps the board on the screen, in one direction.
float Keep(float at, float whole, float half, float spare)
{
    return whole <= half * 2.0f ? whole * 0.5f : std::clamp(at, half - spare, whole - half + spare);
}
}  // namespace

void MapCamera::SetArea(float width, float height)
{
    m_AreaWidth = width;
    m_AreaHeight = height;
    KeepOnScreen();
}

void MapCamera::KeepOnScreen()
{
    const float scale = GoalScale();
    m_Goal.x = Keep(m_Goal.x, kMapWidth, m_AreaWidth * 0.5f / scale, kPastAcross / scale);
    m_Goal.y = Keep(m_Goal.y, kMapHeight, m_AreaHeight * 0.5f / scale, kPastDown / scale);
    if (m_Size == 0)
    {
        m_Goal.y = kMapMiddle.y + kWholeUp / scale;
    }
}

void MapCamera::ShowWhole()
{
    m_Size = 0;
    m_Goal = kMapMiddle;
    m_IsHolding = false;
    KeepOnScreen();
}

void MapCamera::ShowBox(const Box& box)
{
    m_Size = 0;
    for (int size = 1; size < kMapSizes; ++size)
    {
        const float scale = kMapScales[static_cast<size_t>(size)];
        if (box.Width() * scale < m_AreaWidth - kRoomAcross && box.Height() * scale < m_AreaHeight - kRoomDown)
        {
            m_Size = size;
        }
    }
    m_Goal = box.Middle();
    m_Goal.y += kBoxUp / GoalScale();
    Stop();
    KeepOnScreen();
}

void MapCamera::Zoom(int steps, Point screen, Point place)
{
    const int size = std::clamp(m_Size + steps, 0, kMapSizes - 1);
    if (size == m_Size)
    {
        return;
    }
    m_Size = size;
    StopSliding();
    m_IsHolding = true;
    m_HeldPlace = place;
    m_HeldScreen = screen;
    m_Goal = HeldMiddle(GoalScale());
    KeepOnScreen();
}

Point MapCamera::HeldMiddle(float scale) const
{
    return { m_HeldPlace.x - (m_HeldScreen.x - m_AreaWidth * 0.5f) / scale,
             m_HeldPlace.y - (m_HeldScreen.y - m_AreaHeight * 0.5f) / scale };
}

void MapCamera::TurnOver()
{
    m_Goal.x = kMapWidth - m_Goal.x;
    m_IsHolding = false;
}

void MapCamera::Push(Point speed)
{
    m_IsHolding = false;
    m_Speed.x = speed.x != 0.0f ? speed.x : m_Speed.x;
    m_Speed.y = speed.y != 0.0f ? speed.y : m_Speed.y;
}

void MapCamera::Stop()
{
    m_IsHolding = false;
    StopSliding();
}

Point MapCamera::Drag(Point pixels, float seconds)
{
    m_IsHolding = false;
    m_Goal.x -= pixels.x / m_Scale;
    m_Goal.y -= pixels.y / m_Scale;
    KeepOnScreen();
    // How fast it goes on when let go: an average, newer moves counting more.
    const float share = std::min(1.0f, seconds * 12.0f);
    m_Speed.x += (pixels.x / std::max(seconds, 0.001f) - m_Speed.x) * share;
    m_Speed.y += (pixels.y / std::max(seconds, 0.001f) - m_Speed.y) * share;
    StepScale(seconds);
    return m_Goal;
}

Point MapCamera::Move(Point middle, float seconds)
{
    const float scale = GoalScale();
    if (m_Speed != Point{})
    {
        // Let go, it slides on.
        m_Goal.x -= m_Speed.x * seconds / scale;
        m_Goal.y -= m_Speed.y * seconds / scale;
        KeepOnScreen();
        middle = m_Goal;
        m_Speed.x = Toward(m_Speed.x, 0.0f, seconds, 5.0f, 8.0f);
        m_Speed.y = Toward(m_Speed.y, 0.0f, seconds, 5.0f, 8.0f);
    }
    const bool zooms = StepScale(seconds);
    if (m_IsHolding && zooms)
    {
        const float left = std::fabs(std::log(m_Scale / scale));
        if (left < 0.0001f)
        {
            return m_Goal;
        }
        // Toward the place that keeps the one held there. Where the board's
        // edge keeps it from that, slowly to where it may be.
        const Point held = HeldMiddle(m_Scale);
        const Point end = HeldMiddle(scale);
        const float done = 1.0f - std::min(1.0f, left / 0.69f);
        return { held.x - (end.x - m_Goal.x) * done, held.y - (end.y - m_Goal.y) * done };
    }
    m_IsHolding = m_IsHolding && m_Scale != scale;
    const float close = 0.4f / scale;
    return { Toward(middle.x, m_Goal.x, seconds, 8.0f, close), Toward(middle.y, m_Goal.y, seconds, 8.0f, close) };
}

bool MapCamera::StepScale(float seconds)
{
    const float was = m_Scale;
    const float scale = GoalScale();
    m_Scale = scale * std::exp(Toward(std::log(m_Scale / scale), 0.0f, seconds, 9.0f, 0.006f));
    return m_Scale != was;
}
