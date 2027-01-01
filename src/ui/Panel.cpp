#include "ui/Panel.h"

#include "Easing.h"
#include "Screen.h"
#include "data/BoardData.h"
#include "data/Topics.h"
#include "ui/TextLines.h"

#include "deki-2d/ShapeComponent.h"
#include "deki-2d/TextComponent.h"

#include <deki/Object.h>

#include <algorithm>
#include <cmath>

namespace
{
// Where the scene has the text, and how high a line of it is, in pixels;
// about how many characters fit in one; and where the items go under it.
constexpr float kTextTop = 204.0f;
constexpr float kLineHeight = 23.2f;
constexpr size_t kLineLength = 45;
constexpr float kItemsAfter = 20.0f;
constexpr float kItemStep = 54.0f;
// A longer title is in smaller letters.
constexpr size_t kLongTitle = 20;
// How far an item's name and note are from its middle.
constexpr float kNameUp = 10.0f;
constexpr float kNoteDown = 10.0f;
constexpr float kItemPadding = 14.0f;

const Deki::Color kButton(24, 38, 64);
const Deki::Color kButtonHovered(38, 58, 94);
const Deki::Color kButtonChosen(56, 92, 150);
const Deki::Color kChosenText(255, 255, 255);
const Deki::Color kOtherText(150, 168, 198);

}  // namespace

void Panel::AddButton(Deki::Scene* scene, Button::Kind kind, int index, const std::string& name)
{
    Button button{ .kind = kind, .index = index };
    button.object = FindObject(scene, name);
    button.back = FindShape(scene, name + "Back");
    button.text = FindText(scene, name + "Text");
    if (button.object && button.back)
    {
        // Where the scene put it.
        const Deki::Object* const back = button.back->GetOwner();
        const float width = button.back->width * kPixelsPerMeter;
        const float height = button.back->height * kPixelsPerMeter;
        const float left =
            kScreenWidth * 0.5f + (button.object->GetX() + back->GetX()) * kPixelsPerMeter - width * 0.5f;
        const float top =
            kScreenHeight * 0.5f - (button.object->GetY() + back->GetY()) * kPixelsPerMeter - height * 0.5f;
        button.box = button.home = { left, top, left + width, top + height };
    }
    if (button.text)
    {
        button.fontSize = button.text->fontSize;
        button.textWidth = button.text->width * kPixelsPerMeter;
    }
    m_Buttons.push_back(button);
}

void Panel::Find(Deki::Scene* scene)
{
    using Kind = Button::Kind;
    const auto addAll = [&](Kind kind, int count, const std::string& name)
    {
        for (int i = 0; i < count; ++i)
        {
            AddButton(scene, kind, i, name + std::to_string(i));
        }
    };
    m_Buttons.clear();
    addAll(Kind::Topic, std::min(kTopicRows, static_cast<int>(kTopics.size())), "Row");
    addAll(Kind::Item, kPanelItems, "Item");
    AddButton(scene, Kind::Back, 0, "Back");
    addAll(Kind::Side, kSides, "Side");
    addAll(Kind::Layer, kCopperLayers, "Layer");
    AddButton(scene, Kind::ZoomIn, 0, "Nearer");
    AddButton(scene, Kind::ZoomOut, 0, "Farther");
    for (const Button& button : m_Buttons)
    {
        if (button.kind == Kind::Topic && button.text)
        {
            const Topic& topic = kTopics[static_cast<size_t>(button.index)];
            button.text->SetText(std::string(topic.name));
            SetColour(FindShape(scene, "Row" + std::to_string(button.index) + "Dot"),
                      Deki::Color::FromRGB888(topic.colour));
        }
    }
    for (size_t i = 0; i < m_ItemNotes.size(); ++i)
    {
        m_ItemNotes[i] = FindText(scene, "Item" + std::to_string(i) + "Does");
    }
    m_List = FindObject(scene, "List");
    m_Detail = FindObject(scene, "Detail");
    m_LayerBar = FindObject(scene, "Layers");
    m_Back.Find(scene, "PanelBack");
    m_Edge.Find(scene, "PanelEdge");
    m_Brand.Find(scene, "Brand");
    m_BrandSub.Find(scene, "BrandSub");
    m_Hint.Find(scene, "ListHead");
    m_Foot.Find(scene, "ListFoot");
    m_Title.Find(scene, "DetailTitle");
    m_Text.Find(scene, "DetailText");
    m_Facts.Find(scene, "DetailFacts");
    m_Mark.Find(scene, "DetailMark");
    m_ZoomBack.Find(scene, "ZoomBack");
    m_ZoomText.Find(scene, "ZoomText");
    m_Keys.clear();
    for (const std::string& name : { std::string("Cap"), std::string("CapText") })
    {
        for (int i = 0; FindObject(scene, name + std::to_string(i)); ++i)
        {
            m_Keys.emplace_back().Find(scene, name + std::to_string(i));
        }
    }
}

// ----------------------------------------------------------------------------
// Where everything goes
// ----------------------------------------------------------------------------

namespace
{
Box Moved(const Box& box, Point by)
{
    return { box.left + by.x, box.top + by.y, box.right + by.x, box.bottom + by.y };
}

/// Puts a button at a box, with so much room at the left and right of its text.
void Place(Button& button, const Box& box, float leftRoom, float rightRoom, int fontSize)
{
    button.box = box;
    PutAt(button.object, box.Middle());
    if (button.back)
    {
        button.back->width = box.Width() / kPixelsPerMeter;
        button.back->height = box.Height() / kPixelsPerMeter;
    }
    if (button.text)
    {
        button.text->width = (box.Width() - leftRoom - rightRoom) / kPixelsPerMeter;
        button.text->SetFontSize(fontSize);
        PutFromParent(button.text->GetOwner(), { (leftRoom - rightRoom) * 0.5f, 0.0f });
    }
}

/// What else is on a button: a dot, a key.
Deki::Object* PartOf(const Button& button, const char* part)
{
    return button.object ? button.object->FindChildByName(button.object->GetName() + part) : nullptr;
}
}  // namespace

void Panel::Arrange(const Layout& layout)
{
    m_Layout = layout;
    m_Back.Fill(layout.panel);
    Activate(m_BrandSub.Object(), !layout.IsCompact());
    for (const Fitted& key : m_Keys)
    {
        Activate(key.Object(), !layout.IsCompact());
    }
    for (const Button& button : m_Buttons)
    {
        if (button.kind == Button::Kind::Topic)
        {
            Activate(PartOf(button, "Key"), !layout.IsCompact());
        }
    }
    if (layout.IsCompact())
    {
        ArrangeCompact();
    }
    else
    {
        ArrangeWide();
    }
}

void Panel::ArrangeWide()
{
    // As the scene has it, moved with the edges of the screen and the map.
    const Point right = { m_Layout.width - kScreenWidth, 0.0f };
    const Point low = { 0.0f, m_Layout.height - kScreenHeight };
    const Point lowRight = { right.x, low.y };
    m_Edge.Fill({ m_Layout.panel.left, 0.0f, m_Layout.panel.left + 1.0f, m_Layout.height });
    for (Fitted* const thing : { &m_Brand, &m_BrandSub, &m_Hint, &m_Foot, &m_Title, &m_Text, &m_Mark })
    {
        thing->Restore(right);
    }
    for (Fitted& key : m_Keys)
    {
        key.Restore(right);
    }
    for (Fitted* const thing : { &m_Facts, &m_ZoomBack, &m_ZoomText })
    {
        thing->Restore(lowRight);
    }
    if (m_Hint.Text() && m_Foot.Text())
    {
        m_Hint.Text()->SetText("Pick a topic, or click a part or a wire");
        m_Hint.Text()->align = Deki2D::TextAlign::Left;
        m_Foot.Text()->SetText("Drag to move.  Wheel to zoom.");
        Activate(m_Foot.Object(), true);
    }
    for (Button& button : m_Buttons)
    {
        using Kind = Button::Kind;
        const bool isLow = button.kind == Kind::Side || button.kind == Kind::Layer;
        const bool isZoom = button.kind == Kind::ZoomIn || button.kind == Kind::ZoomOut;
        const float room = (button.home.Width() - button.textWidth) * 0.5f;
        Place(button, Moved(button.home, isZoom ? lowRight : isLow ? low : right), room, room, button.fontSize);
        PutFromParent(PartOf(button, "Dot"),
                      { (button.kind == Kind::Topic ? 26.0f : 14.0f) - button.box.Width() * 0.5f, 0.0f });
    }
}

void Panel::ArrangeCompact()
{
    const CompactPanel places = CompactPanelFor(m_Layout);
    m_Edge.Fill(places.edge);
    m_Brand.Fill(places.brand, 20);
    m_Hint.Fill(places.hint, 14);
    m_Foot.Fill(places.foot, 14);
    if (m_Hint.Text() && m_Foot.Text())
    {
        constexpr float kWholeHint = 190.0f;
        m_Hint.Text()->SetText(places.hint.Width() < kWholeHint ? "Pick a topic" : "Pick a topic, a part or a wire");
        m_Hint.Text()->align = Deki2D::TextAlign::Right;
        m_Foot.Text()->SetText("Drag to move.  Two fingers to zoom.");
        Activate(m_Foot.Object(), places.hasFoot);
    }
    m_Mark.Fill(places.mark);
    m_ZoomBack.Fill({ places.farther.left, places.zoomText.top, places.nearer.right, places.zoomText.bottom });
    m_ZoomText.Fill(places.zoomText);
    for (Button& button : m_Buttons)
    {
        const size_t index = static_cast<size_t>(button.index);
        switch (button.kind)
        {
            case Button::Kind::Topic:
                Place(button, places.topics[index], 32.0f, 2.0f, kCompactTextSize);
                PutFromParent(PartOf(button, "Dot"), { 17.0f - button.box.Width() * 0.5f, 0.0f });
                break;
            // ShowItems does, under the text.
            case Button::Kind::Item: break;
            case Button::Kind::Back: Place(button, places.back, 0.0f, 0.0f, button.fontSize); break;
            case Button::Kind::Side: Place(button, places.sides[index], 0.0f, 0.0f, 15); break;
            case Button::Kind::Layer:
                Place(button, places.layers[index], 16.0f, 0.0f, 15);
                PutFromParent(PartOf(button, "Dot"), { 12.0f - button.box.Width() * 0.5f, 0.0f });
                break;
            case Button::Kind::ZoomIn: Place(button, places.nearer, 0.0f, 0.0f, button.fontSize); break;
            case Button::Kind::ZoomOut: Place(button, places.farther, 0.0f, 0.0f, button.fontSize); break;
        }
    }
}

// ----------------------------------------------------------------------------
// What is said
// ----------------------------------------------------------------------------

std::vector<Box> Panel::WidePlaces(const Selection& selection) const
{
    const float top =
        std::round(kTextTop + kLineHeight * static_cast<float>(LinesOf(selection.text, kLineLength)) + kItemsAfter);
    std::vector<Box> places;
    for (const Button& button : m_Buttons)
    {
        if (button.kind == Button::Kind::Item && static_cast<size_t>(button.index) < selection.items.size())
        {
            const float left = button.home.left + m_Layout.width - kScreenWidth;
            const float down = top + kItemStep * static_cast<float>(button.index);
            places.push_back({ left, down, left + button.home.Width(), down + button.home.Height() });
        }
    }
    return places;
}

void Panel::Show(const Selection& selection)
{
    if (!m_Title.Text() || !m_Text.Text() || !m_Facts.Text())
    {
        return;
    }
    const bool isLong = selection.title.size() > kLongTitle;
    m_Title.Text()->SetText(selection.title);
    m_Facts.Text()->SetText(selection.facts);
    SetColour(m_Mark.Shape(), Deki::Color::FromRGB888(selection.colour));
    if (!m_Layout.IsCompact())
    {
        m_Title.Text()->SetFontSize(isLong ? 26 : 32);
        m_Text.Text()->SetText(selection.text);
        ShowItems(selection, WidePlaces(selection), true);
        return;
    }
    const CompactDetail detail = CompactDetailFor(m_Layout, selection);
    m_Title.Fill(CompactPanelFor(m_Layout).title, isLong ? 17 : 22);
    m_Text.Fill(detail.text, kCompactTextSize);
    m_Text.Text()->SetText(detail.said);
    m_Facts.Fill(detail.facts, 14);
    Activate(m_Facts.Object(), detail.hasFacts);
    ShowItems(selection, detail.items, detail.hasNotes);
}

void Panel::ShowItems(const Selection& selection, std::span<const Box> places, bool hasNotes)
{
    for (Button& button : m_Buttons)
    {
        if (button.kind != Button::Kind::Item)
        {
            continue;
        }
        const size_t index = static_cast<size_t>(button.index);
        button.isShown = index < places.size();
        Activate(button.object, button.isShown);
        if (!button.isShown || !button.text || !m_ItemNotes[index])
        {
            continue;
        }
        const Selection::Item& item = selection.items[index];
        const float padding = m_Layout.IsCompact() ? 10.0f : kItemPadding;
        Place(button, places[index], padding, padding, m_Layout.IsCompact() ? kCompactTextSize : button.fontSize);
        button.text->SetText(std::string(kBoardParts[item.part].title));
        PutFromParent(button.text->GetOwner(), { 0.0f, hasNotes ? -kNameUp : 0.0f });
        Deki2D::TextComponent& note = *m_ItemNotes[index];
        note.SetText(item.note);
        note.SetFontSize(m_Layout.IsCompact() ? 13 : 14);
        note.width = button.text->width;
        PutFromParent(note.GetOwner(), { 0.0f, kNoteDown });
        Activate(note.GetOwner(), hasNotes);
    }
}

const Button* Panel::ButtonAt(Point screen) const
{
    for (const Button& button : m_Buttons)
    {
        if (button.object && button.isShown && button.box.Contains(screen))
        {
            return &button;
        }
    }
    return nullptr;
}

void Panel::Update(Button& button, const State& state)
{
    const bool isChosen = !state.selection.IsEmpty();
    switch (button.kind)
    {
        case Button::Kind::Topic: button.isShown = !isChosen; break;
        case Button::Kind::Item: button.isShown = isChosen && button.object && button.object->IsActive(); break;
        case Button::Kind::Back: button.isShown = isChosen; break;
        case Button::Kind::Side: button.isChosen = static_cast<int>(state.side) == button.index; break;
        case Button::Kind::Layer:
            button.isShown = state.side == Side::Copper;
            button.isChosen = state.layersOn[static_cast<size_t>(button.index)];
            break;
        case Button::Kind::ZoomIn:
        case Button::Kind::ZoomOut: break;
    }
}

void Panel::Paint(Button& button, bool isHovered, float seconds)
{
    if (!button.isShown || !button.back)
    {
        button.glow = 0.0f;
        return;
    }
    button.glow = Toward(button.glow, isHovered ? 1.0f : 0.0f, seconds, 16.0f, 0.02f);
    SetColour(button.back, button.isChosen ? Mix(kButtonChosen, kButtonHovered, button.glow * 0.3f)
                                           : Mix(kButton, kButtonHovered, button.glow));
    if (button.kind == Button::Kind::Side || button.kind == Button::Kind::Layer)
    {
        SetColour(button.text, button.isChosen ? kChosenText : kOtherText);
    }
}

void Panel::Animate(const State& state, float seconds)
{
    Activate(m_List, state.selection.IsEmpty());
    Activate(m_Detail, !state.selection.IsEmpty());
    Activate(m_LayerBar, state.side == Side::Copper);
    // On a phone what is chosen has its place.
    Activate(m_Brand.Object(), !m_Layout.IsCompact() || state.selection.IsEmpty());
    for (Button& button : m_Buttons)
    {
        Update(button, state);
        Paint(button, &button == state.hovered, seconds);
    }
    if (m_ZoomText.Text())
    {
        // "1x", "1.7x".
        const int tenths = static_cast<int>(std::lround(state.times * 10.0f));
        std::string text = std::to_string(tenths / 10);
        if (tenths % 10 != 0)
        {
            text += '.' + std::to_string(tenths % 10);
        }
        m_ZoomText.Text()->SetText(text + 'x');
    }
}
