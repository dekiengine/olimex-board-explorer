#include "map/WirePaths.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <numeric>
#include <optional>
#include <queue>
#include <utility>

namespace
{
constexpr float kNever = WireEntry::kNever;
// Ends this far beside the copper still touch it.
constexpr float kTouch = 0.02f;
// How far a pad may be outside its part's box.
constexpr float kPadRoom = 0.1f;

/// The place on a track nearest to a point.
struct Nearest
{
    Nearest(const BoardTrack& track, Point p)
    {
        const Point start = track.Start();
        const Point end = track.End();
        const float length = track.Length();
        const float ux = length > 0.0f ? (end.x - start.x) / length : 0.0f;
        const float uy = length > 0.0f ? (end.y - start.y) / length : 0.0f;
        along = std::clamp((p.x - start.x) * ux + (p.y - start.y) * uy, 0.0f, length);
        const float x = p.x - start.x - ux * along;
        const float y = p.y - start.y - uy * along;
        away = std::sqrt(x * x + y * y);
    }

    // From the track's start.
    float along;
    float away;
};

/// What a track may be, those that are surely a part's pad first. The tables
/// only say it of the square ones.
enum class Shape : uint8_t
{
    Square,
    Oval,
    // A round pad, or a via.
    Round,
    Long,
};

Shape ShapeOf(const BoardTrack& track)
{
    if (track.isSquare)
    {
        return Shape::Square;
    }
    const int length = std::abs(track.x1 - track.x0) + std::abs(track.y1 - track.y0);
    return length == 0 ? Shape::Round : length <= 4 * track.width ? Shape::Oval : Shape::Long;
}

/// Pads stick out of their part: one end is enough.
bool IsIn(const BoardTrack& pad, const Box& box)
{
    return box.Contains(pad.Start(), kPadRoom) || box.Contains(pad.End(), kPadRoom);
}

bool ShareLayer(const BoardTrack& a, const BoardTrack& b)
{
    return a.layer == b.layer || a.layer == Layer::Through || b.layer == Layer::Through;
}

/// How light that came to `a` comes to `b`, if they touch: where one of them
/// ends on the other.
std::optional<WireEntry> Cross(const BoardTrack& a, const WireEntry& entry, const BoardTrack& b)
{
    WireEntry best;
    const auto consider = [&](float leaves, float enters)
    {
        const float begin = entry.begin + std::fabs(leaves - entry.at);
        if (begin < best.begin)
        {
            best = { begin, enters };
        }
    };
    const auto whereOn = [&](const BoardTrack& on, Point end, auto&& found)
    {
        const Nearest nearest(on, end);
        if (nearest.away <= on.width * 0.005f + kTouch)
        {
            found(nearest.along);
        }
    };
    whereOn(a, b.Start(), [&](float along) { consider(along, 0.0f); });
    whereOn(a, b.End(), [&](float along) { consider(along, b.Length()); });
    whereOn(b, a.Start(), [&](float along) { consider(0.0f, along); });
    whereOn(b, a.End(), [&](float along) { consider(a.Length(), along); });
    return best.begin < kNever ? std::optional(best) : std::nullopt;
}

/// The tracks by the squares of the board they are in, to find what may touch
/// one without a look at all of them: the ground has 1,500.
class Neighbourhood
{
public:
    explicit Neighbourhood(std::span<const BoardTrack* const> tracks)
        : m_Firsts(static_cast<size_t>(kAcross) * kDown + 1)
    {
        m_Spots.reserve(tracks.size());
        for (const BoardTrack* const track : tracks)
        {
            m_Spots.push_back(SpotOf(*track));
        }
        // How many are in each square, then where each one's begin.
        for (const Spot& spot : m_Spots)
        {
            ForSquares(spot, [this](size_t square) { ++m_Firsts[square]; });
        }
        std::partial_sum(m_Firsts.begin(), m_Firsts.end(), m_Firsts.begin());
        m_Tracks.resize(m_Firsts.back());
        for (size_t i = 0; i < m_Spots.size(); ++i)
        {
            ForSquares(m_Spots[i],
                       [this, i](size_t square) { m_Tracks[--m_Firsts[square]] = static_cast<uint16_t>(i); });
        }
    }

    /// Those near a track, some more than once.
    template <typename Visit>
    void Around(size_t index, Visit&& visit) const
    {
        const Spot& own = m_Spots[index];
        ForSquares(own,
                   [&](size_t square)
                   {
                       for (uint16_t i = m_Firsts[square]; i < m_Firsts[square + 1]; ++i)
                       {
                           const size_t other = m_Tracks[i];
                           const Spot& spot = m_Spots[other];
                           if (other != index && spot.left <= own.right && spot.right >= own.left &&
                               spot.top <= own.bottom && spot.bottom >= own.top)
                           {
                               visit(other);
                           }
                       }
                   });
    }

private:
    // In hundredths of a millimetre, as the tracks.
    static constexpr int kSquare = 250;
    static constexpr int kAcross = static_cast<int>(kBoardWidth * 100.0f) / kSquare;
    static constexpr int kDown = static_cast<int>(kBoardHeight * 100.0f) / kSquare;

    struct Spot
    {
        int16_t left, top, right, bottom;
    };

    static Spot SpotOf(const BoardTrack& track)
    {
        const int half = track.width / 2 + 3;
        return { static_cast<int16_t>(std::min(track.x0, track.x1) - half),
                 static_cast<int16_t>(std::min(track.y0, track.y1) - half),
                 static_cast<int16_t>(std::max(track.x0, track.x1) + half),
                 static_cast<int16_t>(std::max(track.y0, track.y1) + half) };
    }

    template <typename Visit>
    static void ForSquares(const Spot& spot, Visit&& visit)
    {
        // What sticks out of the board is in the squares at its edge.
        const int left = std::clamp(spot.left / kSquare, 0, kAcross - 1);
        const int right = std::clamp(spot.right / kSquare, 0, kAcross - 1);
        const int bottom = std::clamp(spot.bottom / kSquare, 0, kDown - 1);
        for (int y = std::clamp(spot.top / kSquare, 0, kDown - 1); y <= bottom; ++y)
        {
            for (int x = left; x <= right; ++x)
            {
                visit(static_cast<size_t>(y * kAcross + x));
            }
        }
    }

    std::vector<Spot> m_Spots;
    // Where the tracks of each square begin in the list of all.
    std::vector<uint16_t> m_Firsts;
    std::vector<uint16_t> m_Tracks;
};

/// Lets light start at a part's pads. False when none of the tracks is one.
bool StartAtPads(std::span<const BoardTrack* const> tracks, const Box& part, float since, std::span<WireEntry> entries)
{
    for (const Shape shape : { Shape::Square, Shape::Oval, Shape::Round })
    {
        bool any = false;
        for (size_t i = 0; i < tracks.size(); ++i)
        {
            if (ShapeOf(*tracks[i]) == shape && IsIn(*tracks[i], part))
            {
                entries[i] = { since, tracks[i]->Length() * 0.5f };
                any = true;
            }
        }
        if (any)
        {
            return true;
        }
    }
    return false;
}

bool IsOnAnyOf(uint16_t part, std::span<const uint16_t> nets, std::span<const size_t> waiting)
{
    return std::ranges::any_of(waiting,
                               [&](size_t i) { return std::ranges::contains(kBoardNets[nets[i]].parts, part); });
}

std::vector<const BoardTrack*> TracksOf(const BoardNet& net)
{
    std::vector<const BoardTrack*> tracks;
    tracks.reserve(net.tracks.size());
    for (const BoardTrack& track : net.tracks)
    {
        tracks.push_back(&track);
    }
    return tracks;
}
}  // namespace

void FollowCopper(std::span<const BoardTrack* const> tracks, Point from, float since, std::span<WireEntry> entries)
{
    const Neighbourhood neighbourhood(tracks);
    std::vector<float> away(tracks.size());
    std::ranges::transform(tracks, away.begin(), [from](const BoardTrack* track) { return track->DistanceTo(from); });
    std::vector<uint16_t> byAway(tracks.size());
    std::iota(byAway.begin(), byAway.end(), uint16_t{ 0 });
    std::ranges::sort(byAway, {}, [&away](uint16_t i) { return away[i]; });

    // The nearest comes first.
    using Next = std::pair<float, uint16_t>;
    std::priority_queue<Next, std::vector<Next>, std::greater<>> next;
    for (size_t i = 0; i < entries.size(); ++i)
    {
        if (entries[i].begin < kNever)
        {
            next.emplace(entries[i].begin, static_cast<uint16_t>(i));
        }
    }
    for (size_t straight = 0;; ++straight)
    {
        while (!next.empty())
        {
            const auto [begin, index] = next.top();
            next.pop();
            if (begin > entries[index].begin)
            {
                // Reached a shorter way since.
                continue;
            }
            neighbourhood.Around(index,
                                 [&](size_t other)
                                 {
                                     if (entries[other].begin <= begin || !ShareLayer(*tracks[index], *tracks[other]))
                                     {
                                         return;
                                     }
                                     const auto entry = Cross(*tracks[index], entries[index], *tracks[other]);
                                     if (entry && entry->begin < entries[other].begin)
                                     {
                                         entries[other] = *entry;
                                         next.emplace(entry->begin, static_cast<uint16_t>(other));
                                     }
                                 });
        }
        while (straight < byAway.size() && entries[byAway[straight]].begin < kNever)
        {
            ++straight;
        }
        if (straight == byAway.size())
        {
            return;
        }
        const uint16_t index = byAway[straight];
        entries[index] = { since + away[index], Nearest(*tracks[index], from).along };
        next.emplace(entries[index].begin, index);
    }
}

std::vector<WireEntry> FollowTracks(std::span<const uint16_t> tracks, const WireSource& source)
{
    std::vector<const BoardTrack*> copper;
    copper.reserve(tracks.size());
    for (const uint16_t track : tracks)
    {
        copper.push_back(&kBoardTracks[track]);
    }
    std::vector<WireEntry> entries(tracks.size());
    Point from = source.place;
    if (source.part >= 0)
    {
        const Box& box = kBoardParts[static_cast<size_t>(source.part)].box;
        from = box.Middle();
        StartAtPads(copper, box, 0.0f, entries);
    }
    FollowCopper(copper, from, 0.0f, entries);
    return entries;
}

std::vector<WireEntry> FollowNets(std::span<const uint16_t> nets, const WireSource& source)
{
    std::vector<WireEntry> entries;
    std::vector<size_t> firsts;
    for (const uint16_t net : nets)
    {
        firsts.push_back(entries.size());
        entries.resize(entries.size() + kBoardNets[net].tracks.size());
    }
    // When the light comes to each part.
    std::vector<float> partAt(kBoardParts.size(), kNever);
    if (source.part >= 0)
    {
        partAt[static_cast<size_t>(source.part)] = 0.0f;
    }
    std::vector<size_t> waiting(nets.size());
    std::iota(waiting.begin(), waiting.end(), size_t{ 0 });
    while (!waiting.empty())
    {
        // The wire that is reached next, and the part it starts at.
        size_t next = 0;
        int start = -1;
        float since = kNever;
        for (size_t i = 0; i < waiting.size(); ++i)
        {
            for (const uint16_t part : kBoardNets[nets[waiting[i]]].parts)
            {
                if (partAt[part] < since)
                {
                    since = partAt[part];
                    start = part;
                    next = i;
                }
            }
        }
        const size_t chosen = waiting[next];
        waiting.erase(waiting.begin() + static_cast<std::ptrdiff_t>(next));

        const BoardNet& net = kBoardNets[nets[chosen]];
        const std::vector<const BoardTrack*> tracks = TracksOf(net);
        const std::span<WireEntry> own = std::span(entries).subspan(firsts[chosen], tracks.size());
        Point from = source.part >= 0 ? kBoardParts[static_cast<size_t>(source.part)].box.Middle() : source.place;
        if (start >= 0)
        {
            const Box& box = kBoardParts[static_cast<size_t>(start)].box;
            from = box.Middle();
            StartAtPads(tracks, box, since, own);
        }
        FollowCopper(tracks, from, start >= 0 ? since : 0.0f, own);

        for (const uint16_t part : net.parts)
        {
            if (!IsOnAnyOf(part, nets, waiting))
            {
                // It leads nowhere else.
                continue;
            }
            for (size_t i = 0; i < tracks.size(); ++i)
            {
                if (own[i].begin < partAt[part] && ShapeOf(*tracks[i]) != Shape::Long &&
                    IsIn(*tracks[i], kBoardParts[part].box))
                {
                    partAt[part] = own[i].begin;
                }
            }
        }
    }
    return entries;
}
