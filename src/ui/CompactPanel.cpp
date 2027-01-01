#include "ui/CompactPanel.h"

#include "data/BoardData.h"
#include "ui/TextLines.h"

#include <algorithm>
#include <cmath>

namespace
{
// Room at the panel's edges and between two things.
constexpr float kEdge = 12.0f;
constexpr float kGap = 6.0f;
// The line at the top: the board's name, or what is chosen and the way back.
constexpr float kHeadTop = 8.0f;
constexpr float kHeadHeight = 34.0f;
constexpr float kBodyTop = kHeadTop + kHeadHeight + 6.0f;
constexpr float kBottom = 8.0f;
constexpr float kFootHeight = 24.0f;
constexpr float kHighestTopic = 48.0f;
constexpr float kLineHeight = 20.5f;
// About how wide a letter is, as a share of its size.
constexpr float kLetterWidth = 0.49f;

// On the map.
constexpr float kMapEdge = 10.0f;
constexpr float kButtonHeight = 40.0f;
constexpr float kSideWidth = 62.0f;
constexpr float kZoomWidth = 38.0f;
constexpr float kButtonGap = 4.0f;
constexpr float kLayerHeight = 34.0f;
constexpr float kLayerWidth = 92.0f;

/// The panel without its edges.
Box InsideOf(const Layout& layout)
{
    return { layout.panel.left + kEdge, layout.panel.top, layout.panel.right - kEdge, layout.panel.bottom - kBottom };
}

/// The `index`th box of some, side by side in `columns`, from `first` on: the
/// place and height of one as wide as they all are.
Box InColumns(const Box& first, int columns, size_t index)
{
    const float width = (first.Width() - kGap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    const float left = first.left + (width + kGap) * static_cast<float>(index % static_cast<size_t>(columns));
    const float top = first.top + (first.Height() + kGap) * static_cast<float>(index / static_cast<size_t>(columns));
    return { left, top, left + width, top + first.Height() };
}

int ColumnsOf(const Layout& layout)
{
    return layout.kind == Layout::Kind::Tall ? 2 : 1;
}

void PlaceTopics(const Layout& layout, CompactPanel& panel)
{
    const Box inside = InsideOf(layout);
    const int columns = ColumnsOf(layout);
    const float top = inside.top + kBodyTop;
    const float rows = static_cast<float>((kTopicRows + columns - 1) / columns);
    const float height = std::min((inside.bottom - top + kGap) / rows - kGap, kHighestTopic);
    for (size_t i = 0; i < panel.topics.size(); ++i)
    {
        panel.topics[i] = InColumns({ inside.left, top, inside.right, top + height }, columns, i);
    }
    // The last one alone in its row fills it.
    panel.topics.back().right = inside.right;
    panel.foot = { inside.left, inside.bottom - kFootHeight, inside.right, inside.bottom };
    panel.hasFoot = panel.topics.back().bottom + kGap <= panel.foot.top;
}

void PlaceMapButtons(const Layout& layout, CompactPanel& panel)
{
    const float bottom = layout.map.height - kBottom;
    const float top = bottom - kButtonHeight;
    for (size_t i = 0; i < panel.sides.size(); ++i)
    {
        const float left = kMapEdge + (kSideWidth + kButtonGap) * static_cast<float>(i);
        panel.sides[i] = { left, top, left + kSideWidth, bottom };
    }
    const float right = layout.map.width - kMapEdge;
    panel.nearer = { right - kZoomWidth, top, right, bottom };
    panel.zoomText = { panel.nearer.left - kZoomWidth, top, panel.nearer.left, bottom };
    panel.farther = { panel.zoomText.left - kZoomWidth, top, panel.zoomText.left, bottom };
    const float count = static_cast<float>(kCopperLayers);
    const float width =
        std::min(kLayerWidth, (layout.map.width - 2.0f * kMapEdge - kButtonGap * (count - 1.0f)) / count);
    for (size_t i = 0; i < panel.layers.size(); ++i)
    {
        const float left = kMapEdge + (width + kButtonGap) * static_cast<float>(i);
        panel.layers[i] = { left, top - kGap - kLayerHeight, left + width, top - kGap };
    }
}

// Ways to show the parts to go on to, from the best.
struct ItemShape
{
    int columns;
    float height;
    bool hasNotes;
};
constexpr ItemShape kTallShapes[] = { { 1, 42.0f, true }, { 2, 42.0f, true }, { 2, 36.0f, false } };
constexpr ItemShape kLowShapes[] = { { 1, 42.0f, true }, { 1, 32.0f, false }, { 2, 32.0f, false } };
constexpr float kItemPadding = 10.0f;
constexpr float kNoteSize = 13.0f;

bool NotesFit(const Selection& selection, float width)
{
    const size_t length = static_cast<size_t>((width - 2.0f * kItemPadding) / (kNoteSize * kLetterWidth));
    return std::ranges::all_of(selection.items,
                               [length](const Selection::Item& item) { return item.note.size() <= length; });
}
}  // namespace

CompactPanel CompactPanelFor(const Layout& layout)
{
    CompactPanel panel;
    const Box inside = InsideOf(layout);
    const Box head = { inside.left, inside.top + kHeadTop, inside.right, inside.top + kHeadTop + kHeadHeight };
    const bool isUnder = layout.kind == Layout::Kind::Tall;
    panel.edge = isUnder ? Box{ 0.0f, layout.panel.top, layout.width, layout.panel.top + 1.0f }
                         : Box{ layout.panel.left, 0.0f, layout.panel.left + 1.0f, layout.height };
    constexpr float kBrandWidth = 130.0f;
    panel.brand = { head.left, head.top, head.left + kBrandWidth, head.bottom };
    panel.hint = { panel.brand.right, head.top, head.right, head.bottom };

    constexpr float kBackWidth = 84.0f;
    constexpr float kMarkWidth = 5.0f;
    panel.back = { head.right - kBackWidth, head.top, head.right, head.bottom };
    panel.mark = { head.left, head.top + 4.0f, head.left + kMarkWidth, head.bottom - 4.0f };
    panel.title = { panel.mark.right + 8.0f, head.top, panel.back.left - kGap, head.bottom };

    PlaceTopics(layout, panel);
    PlaceMapButtons(layout, panel);
    return panel;
}

CompactDetail CompactDetailFor(const Layout& layout, const Selection& selection)
{
    CompactDetail detail;
    detail.said = selection.text;
    for (size_t at = detail.said.find("\n\n"); at != std::string::npos; at = detail.said.find("\n\n", at))
    {
        detail.said.erase(at, 1);
    }

    const Box inside = InsideOf(layout);
    const float top = inside.top + kBodyTop;
    const float letters = inside.Width() / (static_cast<float>(kCompactTextSize) * kLetterWidth);
    const float lines = static_cast<float>(LinesOf(detail.said, static_cast<size_t>(letters)));
    detail.text = { inside.left, top, inside.right, std::min(top + std::ceil(lines * kLineHeight), inside.bottom) };

    const float itemsTop = detail.text.bottom + kGap;
    const size_t count = std::min(selection.items.size(), static_cast<size_t>(kPanelItems));
    const auto placesOf = [&](const ItemShape& shape)
    {
        std::vector<Box> places;
        for (size_t i = 0; i < count; ++i)
        {
            const Box box =
                InColumns({ inside.left, itemsTop, inside.right, itemsTop + shape.height }, shape.columns, i);
            if (box.bottom <= inside.bottom)
            {
                places.push_back(box);
            }
        }
        return places;
    };
    for (const ItemShape& shape : layout.kind == Layout::Kind::Tall ? kTallShapes : kLowShapes)
    {
        const float width = inside.Width() / static_cast<float>(shape.columns) - kGap;
        detail.hasNotes = shape.hasNotes;
        if (shape.hasNotes && !NotesFit(selection, width))
        {
            continue;
        }
        detail.items = placesOf(shape);
        if (detail.items.size() == count)
        {
            break;
        }
    }

    detail.facts = { inside.left, inside.bottom - kFootHeight, inside.right, inside.bottom };
    const float end = detail.items.empty() ? detail.text.bottom : detail.items.back().bottom;
    detail.hasFacts = end <= detail.facts.top;
    return detail;
}
