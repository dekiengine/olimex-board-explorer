#include "map/WireLight.h"

#include "map/WirePainter.h"

#include <deki/LogSystem.h>
#include <deki/Time.h>

#include <algorithm>
#include <cmath>

namespace
{
// Of each frame. Painting the wires of a large chip takes longer than one.
constexpr uint64_t kPaintMicroseconds = 9000;
// Less while it spreads, so that every frame has about the same to do.
constexpr uint64_t kSpreadPaintMicroseconds = 4000;
constexpr uint64_t kEraseMicroseconds = 2000;
// How long the light takes to the edge of the view.
constexpr float kSpreadSeconds = 0.7f;
}  // namespace

void WireLight::SpreadFrom(Point place, float radius)
{
    m_From = place;
    m_FromRadius = radius;
}

void WireLight::Start(const WireChoice& choice, const MapView& goal)
{
    Stop();
    m_Spreads = true;
    m_Reach = m_FromRadius;
    m_Palette.SetGroundAlone(!choice.nets.empty() && choice.nets[0] >= kBoardGround);

    const Point from = goal.ToBoard(m_From);
    std::vector<LitTrack> beside;
    const auto add = [&](const BoardTrack& track, bool isGround)
    {
        if (!goal.Shows(track) && (!choice.isThrough || isGround))
        {
            return;
        }
        // A pad's corners are farther out than its side.
        const float distance = track.DistanceTo(from) - track.width * 0.0075f - 0.15f;
        const LitTrack lit = { static_cast<uint16_t>(&track - kBoardTracks.data()),
                               static_cast<uint16_t>(std::max(distance, 0.0f) * 100.0f), isGround };
        (goal.Reaches(track) ? m_Tracks : beside).push_back(lit);
    };
    for (const uint16_t net : choice.nets)
    {
        for (const BoardTrack& track : kBoardNets[net].tracks)
        {
            add(track, false);
        }
    }
    for (const uint16_t track : choice.groundTracks)
    {
        add(kBoardTracks[track], true);
    }
    // Painted as the light comes to them, those beside the view last.
    std::ranges::sort(m_Tracks, {}, &LitTrack::distance);
    m_InView = m_Tracks.size();
    m_Tracks.insert(m_Tracks.end(), beside.begin(), beside.end());
}

void WireLight::Stop()
{
    // Taken out over the next frames: all at once is seen as a stop.
    for (auto& side : m_Pictures)
    {
        for (MapPicture& picture : side)
        {
            picture.EndLight();
        }
    }
    m_EdgesAreOld = true;
    m_Rests = true;
    m_Tracks.clear();
    m_InView = 0;
}

bool WireLight::Animate(const MapView& view, const Sizes& sizes, float seconds)
{
    m_Changed = false;
    if (m_Rests)
    {
        m_Rests = false;
        return false;
    }
    const uint64_t until = Deki::Time::GetTimeUs() + kPaintMicroseconds;
    if (!EraseNeeded(view, sizes, until))
    {
        return m_Changed;
    }
    if (m_Tracks.empty())
    {
        EraseHidden(view);
        return m_Changed;
    }
    // It spreads where it is seen, also while the next size is painted.
    MapPicture& shown = PictureOf(view.side, sizes.shown);
    if (shown.IsLit() && m_Spreads)
    {
        m_Changed = true;
        Spread(shown, view, seconds);
        if (sizes.shown != sizes.goal)
        {
            shown.Reveal(ReachIn(shown), view.Area(), until);
        }
    }
    MapPicture& next = PictureOf(view.side, sizes.goal);
    const bool wasLit = next.IsLit();
    if (PaintSome(next, view, until) && wasLit)
    {
        EraseHidden(view);
    }
    m_Changed = m_Changed || wasLit != next.IsLit();
    return m_Changed;
}

bool WireLight::EraseNeeded(const MapView& view, const Sizes& sizes, uint64_t until)
{
    // From the picture that shows first, then from the next ones.
    for (const int size : { sizes.shown, sizes.wanted, sizes.goal })
    {
        MapPicture& picture = PictureOf(view.side, size);
        if (picture.IsStale())
        {
            m_Changed = m_Changed || size == sizes.shown;
            if (!picture.Erase(view.Area(), until))
            {
                return false;
            }
        }
    }
    return true;
}

void WireLight::EraseHidden(const MapView& view)
{
    const uint64_t until = Deki::Time::GetTimeUs() + kEraseMicroseconds;
    for (auto& side : m_Pictures)
    {
        for (MapPicture& picture : side)
        {
            if (picture.IsStale() && !picture.Erase(view.Area(), until))
            {
                return;
            }
        }
    }
}

void WireLight::Spread(const MapPicture& picture, const MapView& view, float seconds)
{
    // To the corner of the view farthest from where it starts.
    const float x = std::fabs(m_From.x - view.middle.x) + view.areaWidth * 0.5f / view.scale;
    const float y = std::fabs(m_From.y - view.middle.y) + view.areaHeight * 0.5f / view.scale;
    const float farthest = std::max(m_FromRadius, std::sqrt(x * x + y * y));
    // At one speed, but not past what is painted.
    const float next = m_Reach + (farthest - m_FromRadius) * seconds / kSpreadSeconds;
    m_Reach = std::max(m_Reach, std::min(next, PaintedTo(picture)));
    m_Spreads = m_Reach < farthest;
}

float WireLight::PaintedTo(const MapPicture& picture) const
{
    return picture.Painted() >= m_InView ? kMapWidth + kMapHeight : m_Tracks[picture.Painted()].distance * 0.01f;
}

uint16_t WireLight::ReachIn(const MapPicture& picture) const
{
    if (picture.Painted() >= m_InView && !m_Spreads)
    {
        return MapPicture::kAll;
    }
    return static_cast<uint16_t>(
        std::min(std::min(m_Reach, PaintedTo(picture)) * picture.Scale(), MapPicture::kAll - 1.0f));
}

bool WireLight::PaintSome(MapPicture& picture, const MapView& view, uint64_t until)
{
    if (m_EdgesAreOld)
    {
        m_Palette.ForgetEdges();
        m_EdgesAreOld = false;
    }
    if (picture.Painted() < m_Tracks.size())
    {
        m_Palette.RateColours(view.side);
    }
    if (picture.Painted() == 0)
    {
        picture.StartLight(m_From);
    }
    const uint64_t paintUntil = m_Spreads ? std::min(until, Deki::Time::GetTimeUs() + kSpreadPaintMicroseconds) : until;
    PaintUpTo(m_InView, picture, view, paintUntil);
    if (picture.Painted() >= m_InView || (m_Spreads && PaintedTo(picture) > m_Reach))
    {
        picture.SetLit();
    }
    if (!picture.IsLit())
    {
        return false;
    }
    const uint16_t reach = ReachIn(picture);
    m_Changed = m_Changed || reach != picture.Reach();
    if (!picture.Reveal(reach, view.Area(), until) || reach != MapPicture::kAll)
    {
        return false;
    }
    // Those beside the view, now that it is all there.
    PaintUpTo(m_Tracks.size(), picture, view, paintUntil);
    return picture.Painted() >= m_Tracks.size();
}

void WireLight::PaintUpTo(size_t end, MapPicture& picture, const MapView& view, uint64_t until)
{
    while (picture.Painted() < end && Deki::Time::GetTimeUs() < until)
    {
        const LitTrack& lit = m_Tracks[picture.Painted()];
        if (!PaintTrack(picture, view, lit))
        {
            DEKI_LOG_WARNING("BoardMap: no memory to light more than %u of %u pieces of wire",
                             static_cast<unsigned>(picture.Painted()), static_cast<unsigned>(m_Tracks.size()));
            picture.SetPainted(m_Tracks.size());
            return;
        }
        picture.SetPainted(picture.Painted() + 1);
        m_Palette.EdgesChanged();
        m_Changed = m_Changed || (picture.Reach() == MapPicture::kAll && view.Reaches(kBoardTracks[lit.track]));
    }
}

bool WireLight::PaintTrack(MapPicture& picture, const MapView& view, const LitTrack& lit)
{
    const BoardTrack& track = kBoardTracks[lit.track];
    if (PaintWire(picture, m_Palette, view, track, lit.isGround))
    {
        return true;
    }
    // Room from the pictures not looked at: they are painted again when they are.
    for (auto& side : m_Pictures)
    {
        for (MapPicture& other : side)
        {
            if (&other != &picture)
            {
                other.Erase(view.Area());
            }
        }
    }
    return PaintWire(picture, m_Palette, view, track, lit.isGround);
}
