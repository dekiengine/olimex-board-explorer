#include "data/BoardData.h"

#include <algorithm>
#include <cmath>

float BoardTrack::Length() const
{
    const float dx = (x1 - x0) * 0.01f;
    const float dy = (y1 - y0) * 0.01f;
    return std::sqrt(dx * dx + dy * dy);
}

float BoardTrack::DistanceTo(Point p) const
{
    const Point start = Start();
    const Point end = End();
    const float dx = end.x - start.x;
    const float dy = end.y - start.y;
    const float square = dx * dx + dy * dy;
    // How far along the line its nearest point is, 0 to 1.
    const float along =
        square > 0.0f ? std::clamp(((p.x - start.x) * dx + (p.y - start.y) * dy) / square, 0.0f, 1.0f) : 0.0f;
    const float awayX = p.x - start.x - dx * along;
    const float awayY = p.y - start.y - dy * along;
    return std::sqrt(awayX * awayX + awayY * awayY);
}

int FindPart(std::string_view ref)
{
    const auto it = std::ranges::find(kBoardParts, ref, &BoardPart::ref);
    return it != kBoardParts.end() ? static_cast<int>(it - kBoardParts.begin()) : -1;
}

int FindNet(std::string_view name)
{
    const auto it = std::ranges::find(kBoardNets, name, &BoardNet::name);
    return it != kBoardNets.end() ? static_cast<int>(it - kBoardNets.begin()) : -1;
}
