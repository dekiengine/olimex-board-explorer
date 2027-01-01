#include "map/MapCamera.h"

#include "Easing.h"

#include <algorithm>
#include <cmath>

namespace
{
// Room left at the sides of what is chosen, in pixels.
constexpr float kRoomAcross = 60.0f;
// How far past its sides the board may be moved.
constexpr float kPastAcross = 20.0f;
// Two scales closer than this, as a share, are the same.
constexpr float kSameScale = 1.01f;

/// The nearest to `at` that keeps the board on the screen, in one direction.
float Keep(float at, float whole, float half, float spare)
{
    return whole <= half * 2.0f ? whole * 0.5f : std::clamp(at, half - spare, whole - half + spare);
}
}  // namespace

void MapCamera::SetFrame(const MapFrame& frame)
{
    const bool wasWhole = IsWhole();
    m_Frame = frame;
    Stop();
    if (wasWhole)
    {
        ShowWhole();
    }
    m_GoalScale = std::clamp(m_GoalScale, frame.scales.front(), frame.closest);
    m_Scale = m_GoalScale;
    KeepOnScreen();
}

bool MapCamera::IsWhole() const
{
    return m_GoalScale < m_Frame.scales.front() * kSameScale;
}

int MapCamera::Step() const
{
    int step = 0;
    while (step < kMapSizes - 1 && m_GoalScale * kSameScale > m_Frame.scales[static_cast<size_t>(step) + 1])
    {
        ++step;
    }
    return step;
}

void MapCamera::KeepOnScreen()
{
    const float scale = GoalScale();
    m_Goal.x = Keep(m_Goal.x, kMapWidth, m_Frame.width * 0.5f / scale, kPastAcross / scale);
    m_Goal.y = Keep(m_Goal.y, kMapHeight, m_Frame.height * 0.5f / scale, m_Frame.pastDown / scale);
    if (IsWhole() || kMapHeight * scale <= m_Frame.height)
    {
        m_Goal.y = kMapMiddle.y + m_Frame.wholeUp / scale;
    }
}

void MapCamera::ShowWhole()
{
    m_GoalScale = m_Frame.scales.front();
    m_Goal = kMapMiddle;
    m_IsHolding = false;
    KeepOnScreen();
}

void MapCamera::ShowBox(const Box& box)
{
    const auto fits = [&](float scale)
    {
        return box.Width() * scale < m_Frame.width - kRoomAcross &&
               box.Height() * scale < m_Frame.height - m_Frame.boxRoomDown;
    };
    m_GoalScale = m_Frame.scales.front();
    if (m_Frame.isFitted)
    {
        const float fitting = std::min((m_Frame.width - kRoomAcross) / std::max(box.Width(), 0.1f),
                                       (m_Frame.height - m_Frame.boxRoomDown) / std::max(box.Height(), 0.1f));
        m_GoalScale = std::clamp(fitting, m_Frame.scales.front(), m_Frame.scales.back());
    }
    else if (const auto it = std::find_if(m_Frame.scales.rbegin(), m_Frame.scales.rend(), fits);
             it != m_Frame.scales.rend())
    {
        m_GoalScale = *it;
    }
    m_Goal = box.Middle();
    m_Goal.y += m_Frame.boxUp / GoalScale();
    Stop();
    KeepOnScreen();
}

void MapCamera::Zoom(int steps, Point screen, Point place)
{
    // Between two steps, the way down starts at the nearer one.
    const bool isPast = m_GoalScale > m_Frame.scales[static_cast<size_t>(Step())] * kSameScale;
    const int step = std::clamp(Step() + steps + (isPast && steps < 0 ? 1 : 0), 0, kMapSizes - 1);
    const float scale = m_Frame.scales[static_cast<size_t>(step)];
    if (scale == m_GoalScale || (steps > 0 && scale < m_GoalScale))
    {
        return;
    }
    m_GoalScale = scale;
    StopSliding();
    m_IsHolding = true;
    m_HeldPlace = place;
    m_HeldScreen = screen;
    m_Goal = HeldMiddle(GoalScale());
    KeepOnScreen();
}

Point MapCamera::HeldMiddle(float scale) const
{
    return { m_HeldPlace.x - (m_HeldScreen.x - m_Frame.width * 0.5f) / scale,
             m_HeldPlace.y - (m_HeldScreen.y - m_Frame.height * 0.5f) / scale };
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

void MapCamera::Hold(Point middle)
{
    Stop();
    m_Goal = middle;
    m_GoalScale = m_Scale;
}

void MapCamera::Pinch(float times, Point from, Point to)
{
    const auto fromMiddle = [this](Point screen) -> Point
    { return { (screen.x - m_Frame.width * 0.5f) / m_Scale, (screen.y - m_Frame.height * 0.5f) / m_Scale }; };
    const Point before = fromMiddle(from);
    const Point place = { m_Goal.x + before.x, m_Goal.y + before.y };
    m_Scale = m_GoalScale = std::clamp(m_Scale * times, m_Frame.scales.front(), m_Frame.closest);
    const Point after = fromMiddle(to);
    m_Goal = { place.x - after.x, place.y - after.y };
    KeepOnScreen();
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
