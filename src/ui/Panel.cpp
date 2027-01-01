#include "ui/Panel.h"

#include "Easing.h"
#include "Screen.h"
#include "data/BoardData.h"
#include "data/Topics.h"
#include "ui/SceneUi.h"

#include "deki-2d/ShapeComponent.h"
#include "deki-2d/TextComponent.h"

#include <deki/Object.h>

#include <cmath>
#include <string_view>

namespace
{
// The rows there are for topics in the scene.
constexpr int kRows = 9;
// Where the scene has the text, and how high a line of it is, in pixels;
// about how many characters fit in one; and where the items go under it.
constexpr float kTextTop = 204.0f;
constexpr float kLineHeight = 23.2f;
constexpr size_t kLineLength = 45;
constexpr float kItemsAfter = 20.0f;
constexpr float kItemStep = 54.0f;
constexpr float kPanelMiddle = 1070.0f;
// A longer title is in smaller letters.
constexpr size_t kLongTitle = 20;

const Deki::Color kButton(24, 38, 64);
const Deki::Color kButtonHovered(38, 58, 94);
const Deki::Color kButtonChosen(56, 92, 150);
const Deki::Color kChosenText(255, 255, 255);
const Deki::Color kOtherText(150, 168, 198);

/// How many lines a text takes: broken as the text component does, at the last
/// space that fits.
int LinesOf(std::string_view text)
{
    int lines = 1;
    size_t start = 0;
    size_t space = 0;
    for (size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == '\n')
        {
            ++lines;
            start = i + 1;
            continue;
        }
        if (text[i] == ' ')
        {
            space = i;
        }
        if (i - start >= kLineLength && space > start)
        {
            ++lines;
            start = space + 1;
        }
    }
    return lines;
}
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
        button.box = { left, top, left + width, top + height };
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
    addAll(Kind::Topic, std::min(kRows, static_cast<int>(kTopics.size())), "Row");
    addAll(Kind::Item, kItems, "Item");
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
    m_Title = FindText(scene, "DetailTitle");
    m_Text = FindText(scene, "DetailText");
    m_Facts = FindText(scene, "DetailFacts");
    m_Mark = FindShape(scene, "DetailMark");
    m_ZoomText = FindText(scene, "ZoomText");
}

void Panel::Show(const Selection& selection)
{
    if (!m_Title || !m_Text || !m_Facts)
    {
        return;
    }
    m_Title->SetFontSize(selection.title.size() > kLongTitle ? 26 : 32);
    m_Title->SetText(selection.title);
    m_Text->SetText(selection.text);
    m_Facts->SetText(selection.facts);
    SetColour(m_Mark, Deki::Color::FromRGB888(selection.colour));

    const float top = std::round(kTextTop + kLineHeight * static_cast<float>(LinesOf(selection.text)) + kItemsAfter);
    for (Button& button : m_Buttons)
    {
        if (button.kind != Button::Kind::Item)
        {
            continue;
        }
        const size_t index = static_cast<size_t>(button.index);
        const float height = button.box.Height();
        button.box.top = top + kItemStep * static_cast<float>(index);
        button.box.bottom = button.box.top + height;
        PutAt(button.object, { kPanelMiddle, button.box.top + height * 0.5f });
        button.isShown = index < selection.items.size();
        Activate(button.object, button.isShown);
        if (button.isShown && button.text && m_ItemNotes[index])
        {
            const Selection::Item& item = selection.items[index];
            button.text->SetText(std::string(kBoardParts[item.part].title));
            m_ItemNotes[index]->SetText(item.note);
        }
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
        case Button::Kind::Item:
            button.isShown = static_cast<size_t>(button.index) < state.selection.items.size();
            break;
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
    for (Button& button : m_Buttons)
    {
        Update(button, state);
        Paint(button, &button == state.hovered, seconds);
    }
    if (m_ZoomText)
    {
        static constexpr const char* kSizeNames[kMapSizes] = { "1x", "1.7x", "2.8x" };
        m_ZoomText->SetText(kSizeNames[state.size]);
    }
}
