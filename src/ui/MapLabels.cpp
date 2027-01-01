#include "ui/MapLabels.h"

#include "Screen.h"
#include "data/BoardData.h"
#include "ui/SceneUi.h"

#include "deki-2d/ShapeComponent.h"
#include "deki-2d/TextComponent.h"

#include <deki/Object.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace
{
// In pixels: a label's height, its room to the part, to the edges and to the
// next one, and what is kept free for the buttons.
constexpr float kHeight = 26.0f;
constexpr float kGap = 6.0f;
constexpr float kEdge = 6.0f;
constexpr float kApartAcross = 3.0f;
constexpr float kApartDown = 2.0f;
constexpr float kTopRoom = 4.0f;
constexpr float kButtonsRoom = 70.0f;
constexpr float kPadding = 22.0f;
// About how wide a letter is.
constexpr float kLetterWidth = 8.5f;

/// The middle of a label as wide as `width` for a part, clear of those `taken`:
/// above it, or under it, or on it. Nothing when there is no room.
std::optional<Point> FindRoom(const Box& part, float width, const MapView& view, std::vector<Box>& taken)
{
    if (part.right <= 0.0f || part.left >= view.areaWidth)
    {
        return std::nullopt;
    }
    const float x =
        std::clamp((part.left + part.right) * 0.5f, width * 0.5f + kEdge, view.areaWidth - width * 0.5f - kEdge);
    for (const float y :
         { part.top - kGap - kHeight * 0.5f, part.bottom + kGap + kHeight * 0.5f, (part.top + part.bottom) * 0.5f })
    {
        const Box box = { x - width * 0.5f - kApartAcross, y - kHeight * 0.5f - kApartDown,
                          x + width * 0.5f + kApartAcross, y + kHeight * 0.5f + kApartDown };
        if (box.top > kTopRoom && box.bottom < view.areaHeight - kButtonsRoom &&
            std::ranges::none_of(taken, [&box](const Box& other) { return box.Overlaps(other); }))
        {
            taken.push_back(box);
            return Point{ std::round(x), std::round(y) };
        }
    }
    return std::nullopt;
}
}  // namespace

void Label::Find(Deki::Scene* scene, const std::string& name)
{
    m_Object = FindObject(scene, name);
    m_Back = FindShape(scene, name + "Back");
    m_Text = FindText(scene, name + "Text");
}

bool Label::IsShown() const
{
    return m_Object && m_Object->IsActive();
}

void Label::Show(bool isShown)
{
    Activate(m_Object, isShown);
}

void Label::SetText(std::string_view text)
{
    if (text != m_Shown)
    {
        m_Shown = text;
        m_Text->SetText(m_Shown);
        m_IsWidthKnown = false;
    }
}

void Label::MoveTo(Point screen)
{
    PutAt(m_Object, screen);
}

float Label::Width()
{
    if (!m_IsWidthKnown)
    {
        const int32_t width = m_Text->GetTextWidth();
        m_IsWidthKnown = width > 0;
        m_Width =
            (m_IsWidthKnown ? static_cast<float>(width) : kLetterWidth * static_cast<float>(m_Shown.size())) + kPadding;
        m_Back->width = m_Width / kPixelsPerMeter;
    }
    return m_Width;
}

void MapLabels::Find(Deki::Scene* scene)
{
    for (size_t i = 0; i < m_Names.size(); ++i)
    {
        m_Names[i].label.Find(scene, "Label" + std::to_string(i));
    }
}

void MapLabels::Show(std::span<const uint16_t> parts, const MapView& view)
{
    std::vector<Box> taken;
    taken.reserve(m_Names.size());
    for (size_t i = 0; i < m_Names.size(); ++i)
    {
        auto& [label, part] = m_Names[i];
        if (!label.IsFound())
        {
            continue;
        }
        std::optional<Point> place;
        if (i < parts.size() && view.Shows(kBoardParts[parts[i]]))
        {
            part = parts[i];
            label.SetText(kBoardParts[parts[i]].title);
            const Box box = view.BoxOf(kBoardParts[parts[i]]);
            const Point low = view.ToScreen({ box.left, box.top });
            const Point high = view.ToScreen({ box.right, box.bottom });
            place = FindRoom({ low.x, low.y, high.x, high.y }, label.Width(), view, taken);
        }
        if (place)
        {
            label.MoveTo(*place);
        }
        label.Show(place.has_value());
    }
}

bool MapLabels::IsNamed(int part) const
{
    return std::ranges::any_of(m_Names, [part](const Name& name) { return name.part == part && name.label.IsShown(); });
}
