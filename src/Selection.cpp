#include "Selection.h"

#include "data/BoardData.h"
#include "data/Topics.h"

#include <algorithm>
#include <ranges>
#include <string_view>

namespace
{
constexpr uint32_t kPartColour = 0x5CE1FF;
constexpr uint32_t kGroundColour = 0x68CD7C;

template <typename T>
bool Has(const T& list, uint16_t value)
{
    return std::ranges::find(list, value) != std::ranges::end(list);
}

/// How many wires, and how long they are.
std::string FactsOf(std::span<const uint16_t> nets)
{
    if (nets.empty())
    {
        return {};
    }
    float length = 0.0f;
    for (const uint16_t net : nets)
    {
        for (const BoardTrack& track : kBoardNets[net].tracks)
        {
            length += track.Length();
        }
    }
    return std::to_string(nets.size()) + (nets.size() == 1 ? " wire, " : " wires, ") +
           std::to_string(static_cast<int>(length + 0.5f)) + " mm of copper";
}

std::vector<uint16_t> GroundTracksOf(std::span<const uint16_t> parts)
{
    std::vector<uint16_t> tracks;
    for (const uint16_t part : parts)
    {
        const auto& own = kBoardParts[part].groundTracks;
        tracks.insert(tracks.end(), own.begin(), own.end());
    }
    std::ranges::sort(tracks);
    const auto repeated = std::ranges::unique(tracks);
    tracks.erase(repeated.begin(), repeated.end());
    return tracks;
}

/// Parts to go on to, said with what each does.
std::vector<Selection::Item> ItemsOf(std::span<const uint16_t> parts)
{
    std::vector<Selection::Item> items;
    for (const uint16_t part : parts)
    {
        items.push_back({ part, std::string(kBoardParts[part].does) });
    }
    return items;
}

/// The wires a topic is about: all of its first part's, those between two of
/// its parts, and those it names. The processor has too many to show them all.
std::vector<uint16_t> NetsOf(const Topic& topic, bool isProcessor, std::span<const uint16_t> parts)
{
    std::vector<uint16_t> nets;
    for (const uint16_t part : parts)
    {
        const bool takesAll = part == parts.front() && !isProcessor;
        for (const uint16_t net : kBoardParts[part].nets)
        {
            const auto joins = [&](uint16_t other) { return other != part && Has(kBoardNets[net].parts, other); };
            if ((takesAll || std::ranges::any_of(parts, joins)) && !Has(nets, net))
            {
                nets.push_back(net);
            }
        }
    }
    for (const std::string_view name : topic.nets)
    {
        const int net = name.empty() ? -1 : FindNet(name);
        if (net >= 0 && !Has(nets, static_cast<uint16_t>(net)))
        {
            nets.push_back(static_cast<uint16_t>(net));
        }
    }
    return nets;
}

/// What a part is joined to: those to go on to, and what is said of the rest.
struct Joined
{
    std::vector<Selection::Item> items;
    std::string rest;
};

Joined JoinedTo(int part)
{
    const BoardPart& info = kBoardParts[static_cast<size_t>(part)];
    Joined joined;
    if (info.joined.empty())
    {
        return joined;
    }
    for (const auto range : std::views::split(info.joined, '\n'))
    {
        // "HDMI, 12 wires".
        const std::string_view line(range.begin(), range.end());
        const size_t comma = line.rfind(", ");
        const auto isMeant = [&](uint16_t other)
        {
            return other != part && kBoardParts[other].title == line.substr(0, comma) &&
                   !std::ranges::contains(joined.items, other, &Selection::Item::part);
        };
        const auto it =
            comma != std::string_view::npos ? std::ranges::find_if(info.neighbours, isMeant) : info.neighbours.end();
        if (it != info.neighbours.end())
        {
            joined.items.push_back({ *it, std::string(line.substr(comma + 2)) });
        }
        else
        {
            joined.rest += (joined.rest.empty() ? "" : "\n") + std::string(line);
        }
    }
    return joined;
}

std::string TextOf(const BoardPart& part, const Joined& joined)
{
    std::string text(part.does);
    if (!part.power.empty())
    {
        text += "\nRuns on " + std::string(part.power);
    }
    if (std::ranges::any_of(part.neighbours, [](uint16_t p) { return !kBoardParts[p].groundTracks.empty(); }))
    {
        text += "\nGreen is ground (GND)";
    }
    if (joined.items.empty())
    {
        return joined.rest.empty() ? text : text + "\n\n" + joined.rest;
    }
    return text + "\n\n" + (joined.rest.empty() ? "Joined to" : "Joined to these " + joined.rest);
}
}  // namespace

Selection SelectTopic(int index)
{
    const Topic& topic = kTopics[static_cast<size_t>(index)];
    Selection s;
    for (const std::string_view name : topic.parts)
    {
        if (const int part = FindPart(name); part >= 0)
        {
            s.parts.push_back(static_cast<uint16_t>(part));
        }
    }
    if (s.parts.empty())
    {
        return SelectGround(index);
    }
    s.kind = Selection::Kind::Topic;
    s.topic = index;
    s.isBack = topic.isBack;
    s.nets = NetsOf(topic, index == 0, s.parts);
    s.groundTracks = GroundTracksOf(s.parts);
    s.named = s.parts;
    s.title = topic.title;
    s.text = topic.text;
    s.facts = FactsOf(s.nets);
    s.colour = topic.colour;
    s.items = ItemsOf(s.parts);
    return s;
}

Selection SelectPart(int index, int topic)
{
    const BoardPart& part = kBoardParts[static_cast<size_t>(index)];
    Joined joined = JoinedTo(index);
    Selection s;
    s.kind = Selection::Kind::Part;
    s.topic = topic;
    s.part = index;
    s.isBack = part.isBack;
    s.nets.assign(part.nets.begin(), part.nets.end());
    s.groundTracks = GroundTracksOf(part.neighbours);
    s.parts = { static_cast<uint16_t>(index) };
    s.named = s.parts;
    for (const Selection::Item& item : joined.items)
    {
        s.named.push_back(item.part);
    }
    s.title = part.title;
    s.text = TextOf(part, joined);
    s.facts = std::string(part.ref) + (part.nets.empty() ? "" : ":  ") + FactsOf(s.nets);
    s.colour = kPartColour;
    s.items = std::move(joined.items);
    return s;
}

Selection SelectNet(int index)
{
    const BoardNet& net = kBoardNets[static_cast<size_t>(index)];
    Selection s;
    s.kind = Selection::Kind::Net;
    s.nets = { static_cast<uint16_t>(index) };
    // Parts with a name of their own first.
    s.parts.assign(net.parts.begin(), net.parts.end());
    std::ranges::stable_partition(s.parts,
                                  [](uint16_t part)
                                  {
                                      const std::string_view title = kBoardParts[part].title;
                                      return !title.contains("resistor") && !title.contains("capacitor");
                                  });
    s.named = s.parts;
    s.title = net.name;
    s.text = "One wire. It joins these parts:";
    s.facts = FactsOf(s.nets);
    s.colour = kPartColour;
    s.items = ItemsOf(s.parts);
    return s;
}

Selection SelectGround(int topic)
{
    Selection s;
    s.kind = Selection::Kind::Ground;
    s.topic = topic;
    if (topic >= 0)
    {
        s.isBack = false;
    }
    for (size_t net = static_cast<size_t>(kBoardGround); net < kBoardNets.size(); ++net)
    {
        s.nets.push_back(static_cast<uint16_t>(net));
    }
    s.title = "Ground (GND)";
    s.text = kGroundText;
    s.colour = kGroundColour;
    return s;
}
