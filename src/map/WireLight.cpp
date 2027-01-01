#include "map/WireLight.h"

#include <deki/LogSystem.h>
#include <deki/Time.h>

#include <algorithm>
#include <cmath>

namespace
{
// Of each frame. Painting the wires of a large chip takes longer than one.
constexpr uint64_t kPaintMicroseconds = 9000;
// Less while it runs, so that every frame has about the same to do.
constexpr uint64_t kRunPaintMicroseconds = 4000;
constexpr uint64_t kEraseMicroseconds = 2000;
// How long it runs: a short wire is lit sooner.
constexpr float kLeastSeconds = 0.4f;
constexpr float kMostSeconds = 1.5f;
constexpr float kSecondsPerMillimetre = 0.012f;
// The heads fade over the last of it.
constexpr float kFade = 0.25f;
constexpr size_t kMostHeads = 96;
constexpr float kEverywhere = WireEntry::kNever;

float SecondsFor(float millimetres)
{
    return std::min(kLeastSeconds + millimetres * kSecondsPerMillimetre, kMostSeconds);
}
}  // namespace

void WireLight::Start(const WireChoice& choice, const MapView& goal)
{
    Stop();
    m_Runs = true;
    m_Palette.SetGroundAlone(!choice.nets.empty() && choice.nets[0] >= kBoardGround);

    std::vector<LitTrack> beside;
    const std::vector<WireEntry> entries = FollowNets(choice.nets, choice.source);
    size_t next = 0;
    for (const uint16_t net : choice.nets)
    {
        for (const BoardTrack& track : kBoardNets[net].tracks)
        {
            const WireEntry& entry = entries[next++];
            if (choice.isThrough || goal.Shows(track))
            {
                Add(static_cast<uint16_t>(&track - kBoardTracks.data()), entry, false, goal, beside);
            }
        }
    }
    const std::vector<WireEntry> groundEntries = FollowTracks(choice.groundTracks, choice.source);
    for (size_t i = 0; i < groundEntries.size(); ++i)
    {
        if (goal.Shows(kBoardTracks[choice.groundTracks[i]]))
        {
            Add(choice.groundTracks[i], groundEntries[i], true, goal, beside);
        }
    }
    std::ranges::sort(m_Tracks, {}, [](const LitTrack& lit) { return lit.entry.begin; });
    m_InView = m_Tracks.size();
    for (const LitTrack& lit : m_Tracks)
    {
        m_Farthest = std::max(m_Farthest, lit.end);
    }
    m_Tracks.insert(m_Tracks.end(), beside.begin(), beside.end());
}

void WireLight::Add(uint16_t index, const WireEntry& entry, bool isGround, const MapView& goal,
                    std::vector<LitTrack>& beside)
{
    const BoardTrack& track = kBoardTracks[index];
    // A pad is lit at once.
    const float length = track.isSquare ? 0.0f : std::max(entry.at, track.Length() - entry.at);
    (goal.Reaches(track) ? m_Tracks : beside).push_back({ index, isGround, entry, entry.begin + length });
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
    m_Heads.clear();
    m_InView = 0;
    m_Reach = m_Farthest = m_Seconds = 0.0f;
    m_Runs = false;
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
    // It runs where it is seen, also while the next size is painted. Not
    // before all of the last step is there.
    MapPicture& shown = PictureOf(view.side, sizes.shown);
    if (shown.Light().isLit && m_Runs)
    {
        m_Changed = true;
        if (shown.Light().reach >= m_Reach)
        {
            Run(seconds);
        }
        if (sizes.shown != sizes.goal)
        {
            PaintRun(shown, view, std::min(until, Deki::Time::GetTimeUs() + kRunPaintMicroseconds));
        }
    }
    MapPicture& next = PictureOf(view.side, sizes.goal);
    const bool wasLit = next.Light().isLit;
    if (PaintSome(next, view, until) && wasLit)
    {
        EraseHidden(view);
    }
    m_Changed = m_Changed || wasLit != next.Light().isLit;
    FindHeads(shown, view);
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

void WireLight::Run(float seconds)
{
    // A frame that took long is no reason to jump.
    m_Seconds += std::min(seconds, 0.05f);
    const float part = m_Seconds / SecondsFor(m_Farthest);
    if (part >= 1.0f)
    {
        m_Reach = kEverywhere;
        m_Runs = false;
        return;
    }
    // Slower towards the end.
    m_Reach = m_Farthest * part * (2.0f - part);
}

float WireLight::HeadsShown() const
{
    return std::min((1.0f - m_Seconds / SecondsFor(m_Farthest)) / kFade, 1.0f);
}

void WireLight::FindHeads(const MapPicture& picture, const MapView& view)
{
    m_Heads.clear();
    if (!m_Runs || !picture.Light().isLit)
    {
        return;
    }
    const float reach = picture.Light().reach;
    const Box area = view.Area();
    for (size_t i = 0; i < m_InView && m_Tracks[i].entry.begin < reach; ++i)
    {
        const LitTrack& lit = m_Tracks[i];
        if (lit.end <= reach)
        {
            continue;
        }
        const BoardTrack& track = kBoardTracks[lit.track];
        const float length = track.Length();
        const Point start = view.FromBoard(track.Start());
        const Point end = view.FromBoard(track.End());
        for (const float way : { 1.0f, -1.0f })
        {
            const float at = lit.entry.at + way * (reach - lit.entry.begin);
            const Point place = { start.x + (end.x - start.x) * at / length,
                                  start.y + (end.y - start.y) * at / length };
            if (at > 0.0f && at < length && area.Contains(place))
            {
                if (m_Heads.size() == kMostHeads)
                {
                    return;
                }
                m_Heads.push_back({ place, m_Palette.HeadColour(view.Shows(track), lit.isGround) });
            }
        }
    }
}

bool WireLight::PaintSome(MapPicture& picture, const MapView& view, uint64_t until)
{
    MapPicture::Progress& light = picture.Light();
    if (m_EdgesAreOld)
    {
        m_Palette.ForgetEdges();
        m_EdgesAreOld = false;
    }
    m_Palette.RateColours(view.side);
    const uint64_t paintUntil = m_Runs ? std::min(until, Deki::Time::GetTimeUs() + kRunPaintMicroseconds) : until;
    if (light.reach < kEverywhere)
    {
        if (PaintRun(picture, view, paintUntil))
        {
            light.isLit = true;
        }
        return false;
    }
    // Those beside the view, now that it is all there.
    for (; light.next < m_Tracks.size() && Deki::Time::GetTimeUs() < paintUntil; ++light.next)
    {
        const LitTrack& lit = m_Tracks[light.next];
        const BoardTrack& track = kBoardTracks[lit.track];
        PaintTrack(picture, view, lit, { 0.0f, track.Length() });
        m_Changed = m_Changed || view.Reaches(track);
    }
    return light.next >= m_Tracks.size();
}

bool WireLight::PaintRun(MapPicture& picture, const MapView& view, uint64_t until)
{
    MapPicture::Progress& light = picture.Light();
    while (light.reach < m_Reach)
    {
        if (light.next == 0)
        {
            light.goal = m_Reach;
        }
        for (; light.next < m_InView && m_Tracks[light.next].entry.begin < light.goal; ++light.next)
        {
            const LitTrack& lit = m_Tracks[light.next];
            if (lit.end <= light.reach && lit.entry.begin < light.reach)
            {
                continue;
            }
            if (Deki::Time::GetTimeUs() >= until)
            {
                return false;
            }
            PaintNew(picture, view, lit);
        }
        light.reach = light.goal;
        light.next = light.reach < kEverywhere ? 0 : m_InView;
    }
    return true;
}

bool WireLight::PaintNew(MapPicture& picture, const MapView& view, const LitTrack& lit)
{
    const BoardTrack& track = kBoardTracks[lit.track];
    const float length = track.Length();
    const float at = lit.entry.at;
    const float was = picture.Light().reach - lit.entry.begin;
    const float now = picture.Light().goal - lit.entry.begin;
    if (track.isSquare || (was <= 0.0f && now >= std::max(at, length - at)))
    {
        return PaintTrack(picture, view, lit, { 0.0f, length });
    }
    if (was <= 0.0f)
    {
        return PaintTrack(picture, view, lit, { std::max(at - now, 0.0f), std::min(at + now, length) });
    }
    bool isPainted = true;
    if (at + was < length)
    {
        isPainted = PaintTrack(picture, view, lit, { at + was, std::min(at + now, length) });
    }
    if (at - was > 0.0f)
    {
        isPainted = PaintTrack(picture, view, lit, { std::max(at - now, 0.0f), at - was }) && isPainted;
    }
    return isPainted;
}

bool WireLight::PaintTrack(MapPicture& picture, const MapView& view, const LitTrack& lit, Stretch stretch)
{
    const BoardTrack& track = kBoardTracks[lit.track];
    m_Palette.EdgesChanged();
    if (PaintWire(picture, m_Palette, view, track, stretch, lit.isGround))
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
    if (PaintWire(picture, m_Palette, view, track, stretch, lit.isGround))
    {
        return true;
    }
    DEKI_LOG_WARNING("BoardMap: no memory to light all of %u pieces of wire", static_cast<unsigned>(m_Tracks.size()));
    return false;
}
