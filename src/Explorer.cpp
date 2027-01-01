#include "Explorer.h"

#include "BoardMap.h"
#include "Easing.h"
#include "Screen.h"
#include "data/BoardData.h"
#include "data/Topics.h"
#include "ui/SceneUi.h"

#include "deki-input/DekiInput.h"
#include "deki-input/Keys.h"
#include "deki-rendering/CameraComponent.h"

#include <deki/Engine.h>
#include <deki/Object.h>
#include <deki/Scene.h>
#include <deki/Time.h>
#include <deki/providers/IRenderSystem.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
// A press that moved farther than this, in pixels, moves the map.
constexpr float kDragStarts = 5.0f;
// How far past the map's edge it may still be moved.
constexpr float kDragRoom = 100.0f;
// A finger moves more before it does, and finds parts this far from it.
constexpr float kFingerDragStarts = 10.0f;
constexpr float kFingerReach = 12.0f;
// What an arrow key gives the map, in pixels a second.
constexpr float kKeySpeed = 900.0f;
// How long a side takes to go, and the next to come.
constexpr float kLeaveSeconds = 0.09f;
constexpr float kComeSeconds = 0.16f;
// How dark the board is before the names come.
constexpr float kDarkForNames = 0.6f;
// The longest step a frame makes, so that nothing jumps after a long one.
constexpr float kLongestFrame = 0.05f;

/// Slow at both ends.
float Smooth(float share)
{
    return share * share * (3.0f - 2.0f * share);
}
}  // namespace

bool Explorer::Pointer::IsDragging() const
{
    return isDown && dragged > (isFinger ? kFingerDragStarts : kDragStarts);
}

Explorer::~Explorer()
{
    DekiInput::DekiInput::UnregisterEventCallback(m_Listener);
}

void Explorer::Start()
{
    Deki::Scene* const scene = GetOwner()->GetOwnerScene();
    if (Deki::Object* const map = FindObject(scene, "Map"))
    {
        m_Map = map->GetComponent<BoardMap>();
    }
    m_Panel.Find(scene);
    m_Labels.Find(scene);
    m_Tip.Find(scene, "Tip");
    m_PointerObject = FindObject(scene, "Pointer");
    m_View = FindObject(scene, "Camera");
    m_Pointer.at = { kScreenWidth * 0.5f, kScreenHeight * 0.5f };
    m_Listener = DekiInput::DekiInput::RegisterEventCallback([this](const DekiInput::InputEvent& e) { OnInput(e); });
    FitScreen();
    if (m_Map)
    {
        m_Map->Look(m_Camera.Goal(), m_Camera.Scale());
    }
    ShowFirst();
}

void Explorer::FitScreen()
{
    const Deki::IRenderSystem* const screen = Deki::Engine::GetInstance().GetRenderSystem();
    const int width = screen ? static_cast<int>(screen->GetScreenWidth()) : 0;
    const int height = screen ? static_cast<int>(screen->GetScreenHeight()) : 0;
    const Layout layout =
        width > 0 && height > 0 ? LayoutFor(width, height, PagePixels()) : LayoutFor(kScreenWidth, kScreenHeight, 1.0f);
    if (layout == m_Layout)
    {
        return;
    }
    m_Layout = layout;
    // The scene's top left corner stays in the screen's.
    PutAt(m_View, { layout.width * 0.5f, layout.height * 0.5f });
    if (auto* const camera = m_View ? m_View->GetComponent<DekiRendering::CameraComponent>() : nullptr)
    {
        camera->orthoHeight = layout.height / kPixelsPerMeter;
    }
    m_Panel.Arrange(layout);
    m_Camera.SetFrame(layout.map);
    m_Pointer.isDown = false;
    m_Pinched.reset();
    if (m_Map)
    {
        const bool isScenes = width == kScreenWidth && height == kScreenHeight && !layout.IsCompact();
        m_Map->Fit(layout.map.width, layout.map.height, layout.density, !isScenes);
    }
    if (!m_Selection.IsEmpty())
    {
        m_Panel.Show(m_Selection);
        GoToSelection();
    }
}

void Explorer::ShowFirst()
{
    if (showFirst == "copper")
    {
        TurnTo(Side::Copper);
    }
    else if (const auto topic = std::ranges::find(kTopics, showFirst, &Topic::name); topic != kTopics.end())
    {
        ChooseTopic(static_cast<int>(topic - kTopics.begin()));
    }
    else if (const int part = FindPart(showFirst); part >= 0)
    {
        Choose(SelectPart(part));
    }
}

void Explorer::Update()
{
    const float seconds = std::min(Deki::Time::GetDeltaTimeF() * 0.001f, kLongestFrame);
    // The panel first, so the screen is not empty, then the pictures.
    if (m_Waited < 2)
    {
        ++m_Waited;
    }
    else if (m_Map)
    {
        m_Map->Load();
    }
    FitScreen();
    Tour(seconds);
    if (m_Map)
    {
        MoveMap(seconds);
        const bool isNamed = m_Dark > kDarkForNames && m_Seen >= 1.0f && m_Map->View().side == m_Side;
        m_Panel.Animate({ .selection = m_Selection,
                          .side = m_Side,
                          .layersOn = m_LayersOn,
                          .times = m_Camera.Times(),
                          .hovered = m_Pointer.IsDragging() || (m_Pointer.isFinger && !m_Pointer.isDown)
                                         ? nullptr
                                         : m_Panel.ButtonAt(m_Pointer.at) },
                        seconds);
        m_Labels.Show(isNamed ? std::span<const uint16_t>(m_Selection.named) : std::span<const uint16_t>(),
                      m_Map->View());
        ShowTip();
    }
    Activate(m_PointerObject, m_Pointer.isSeen && !m_IsTouring);
    PutAt(m_PointerObject, m_Pointer.at);
}

void Explorer::Tour(float seconds)
{
    m_Idle += seconds;
    if (idleSeconds > 0.0f && m_Idle > idleSeconds && !m_IsTouring && showFirst.empty())
    {
        m_IsTouring = true;
        m_TourTime = 0.0f;
        m_Selection.topic = -1;
    }
    if (!m_IsTouring)
    {
        return;
    }
    m_TourTime -= seconds;
    if (m_TourTime > 0.0f)
    {
        return;
    }
    m_TourTime = topicSeconds;
    // The whole board between two rounds.
    if (m_Selection.topic == static_cast<int>(kTopics.size()) - 1)
    {
        ShowAll();
    }
    else
    {
        ChooseTopic(m_Selection.topic + 1);
    }
}

// ----------------------------------------------------------------------------
// The mouse and the keyboard
// ----------------------------------------------------------------------------

void Explorer::OnInput(const DekiInput::InputEvent& event)
{
    using Type = DekiInput::InputEventType;
    m_Idle = 0.0f;
    m_IsTouring = false;
    const Point at = { static_cast<float>(event.x) / m_Layout.density, static_cast<float>(event.y) / m_Layout.density };
    const bool isFinger = event.touch || event.type == Type::TouchMove || event.type == Type::TouchDown;
    switch (event.type)
    {
        case Type::MouseMove:
        case Type::TouchMove:
            m_Pointer.at = at;
            m_Pointer.isFinger = isFinger;
            m_Pointer.isSeen = !isFinger;
            break;
        case Type::MouseButtonDown:
        case Type::TouchDown:
            m_Pointer.at = at;
            m_Pointer.isFinger = isFinger;
            m_Pointer.isSeen = !isFinger;
            OnPress();
            break;
        case Type::MouseButtonUp:
        case Type::TouchUp: OnRelease(); break;
        case Type::MouseWheel:
            if (IsOnMap(m_Pointer.at))
            {
                Zoom(event.wheel > 0 ? 1 : -1, m_Pointer.at);
            }
            break;
        case Type::Pinch: OnPinch(event, at); break;
        case Type::KeyDown: OnKey(event.key); break;
        default: break;
    }
}

void Explorer::OnPress()
{
    m_Pointer.last = m_Pointer.at;
    m_Pointer.isDown = true;
    m_Pointer.dragged = 0.0f;
    m_Pointer.pressedOn = m_Panel.ButtonAt(m_Pointer.at);
    m_Camera.StopSliding();
}

void Explorer::OnRelease()
{
    const bool isClick = m_Pointer.isDown && !m_Pointer.IsDragging();
    m_Pointer.isDown = false;
    if (!isClick)
    {
        return;
    }
    if (!m_Pointer.pressedOn)
    {
        ClickMap();
    }
    else if (m_Pointer.pressedOn == m_Panel.ButtonAt(m_Pointer.at))
    {
        Press(*m_Pointer.pressedOn);
    }
}

void Explorer::OnPinch(const DekiInput::InputEvent& event, Point middle)
{
    // The finger that was there first neither presses nor moves anything now.
    m_Pointer.isDown = false;
    if (!event.pressed || !m_Map)
    {
        m_Pinched.reset();
    }
    else if (m_Pinched)
    {
        m_Camera.Pinch(event.pinch, *m_Pinched, middle);
        m_Pinched = middle;
    }
    else if (IsOnMap(middle))
    {
        m_Camera.Hold(m_Map->View().middle);
        m_Pinched = middle;
    }
}

void Explorer::OnKey(uint32_t key)
{
    namespace Keys = DekiInput::Keys;
    const int topics = static_cast<int>(kTopics.size());
    if (key >= '1' && key < '1' + static_cast<uint32_t>(topics))
    {
        ChooseTopic(static_cast<int>(key - '1'));
        return;
    }
    const Point middle = { m_Layout.map.width * 0.5f, m_Layout.map.height * 0.5f };
    switch (key)
    {
        case Keys::Esc: ShowAll(); break;
        case Keys::Space: ChooseTopic((m_Selection.topic + 1) % topics); break;
        case Keys::Left: m_Camera.Push({ kKeySpeed, 0.0f }); break;
        case Keys::Right: m_Camera.Push({ -kKeySpeed, 0.0f }); break;
        case Keys::Up: m_Camera.Push({ 0.0f, kKeySpeed }); break;
        case Keys::Down: m_Camera.Push({ 0.0f, -kKeySpeed }); break;
        case '+':
        case '=': Zoom(1, middle); break;
        case '-': Zoom(-1, middle); break;
        case 't':
        case 'T': TurnTo(Side::Front); break;
        case 'b':
        case 'B': TurnTo(Side::Back); break;
        case 'c':
        case 'C': TurnTo(Side::Copper); break;
        default: break;
    }
}

void Explorer::Press(const Button& button)
{
    const size_t index = static_cast<size_t>(button.index);
    switch (button.kind)
    {
        case Button::Kind::Topic: ChooseTopic(button.index); break;
        case Button::Kind::Item:
            if (index < m_Selection.items.size())
            {
                Choose(SelectPart(m_Selection.items[index].part, m_Selection.topic));
            }
            break;
        case Button::Kind::Back: GoBack(); break;
        case Button::Kind::Side: TurnTo(static_cast<Side>(button.index)); break;
        case Button::Kind::Layer: m_LayersOn[index] = !m_LayersOn[index]; break;
        case Button::Kind::ZoomIn: OnKey('+'); break;
        case Button::Kind::ZoomOut: OnKey('-'); break;
    }
}

bool Explorer::IsOnMap(Point screen) const
{
    return m_Map && screen.x < m_Layout.map.width && screen.y < m_Layout.map.height;
}

void Explorer::ClickMap()
{
    if (!IsOnMap(m_Pointer.at))
    {
        return;
    }
    m_Clicked = m_Map->View().FromScreen(m_Pointer.at);
    m_ClickedSide = m_Side;
    const float reach = m_Pointer.isFinger ? kFingerReach : 0.0f;
    if (const int part = m_Map->View().PartAt(m_Pointer.at, reach); part >= 0)
    {
        Choose(SelectPart(part));
    }
    else if (IsGroundUnderPointer())
    {
        Choose(SelectGround());
    }
    else if (const int net = m_Map->NetAt(m_Pointer.at); net >= 0)
    {
        Choose(SelectNet(net));
    }
    else if (!m_Selection.IsEmpty())
    {
        ShowAll();
    }
}

// ----------------------------------------------------------------------------
// What is shown
// ----------------------------------------------------------------------------

void Explorer::Choose(Selection selection)
{
    m_Selection = std::move(selection);
    m_LightWaits = true;
    if (m_Side != Side::Copper && m_Selection.isBack)
    {
        m_Side = *m_Selection.isBack ? Side::Back : Side::Front;
    }
    m_Panel.Show(m_Selection);
    GoToSelection();
}

void Explorer::GoToSelection()
{
    if (m_Selection.kind == Selection::Kind::Ground)
    {
        // From the map it stays where it is: that is where it was clicked.
        if (m_Selection.topic >= 0)
        {
            m_Camera.Stop();
            m_Camera.ShowWhole();
        }
        return;
    }
    if (m_Selection.kind == Selection::Kind::Net)
    {
        m_Camera.Stop();
        return;
    }
    MapView view;
    view.side = m_Side;
    Box all = view.BoxOf(kBoardParts[m_Selection.parts.front()]);
    for (const uint16_t part : m_Selection.parts)
    {
        const Box box = view.BoxOf(kBoardParts[part]);
        all = { std::min(all.left, box.left), std::min(all.top, box.top), std::max(all.right, box.right),
                std::max(all.bottom, box.bottom) };
    }
    m_Camera.ShowBox(all);
}

void Explorer::ChooseTopic(int topic)
{
    Choose(SelectTopic(topic));
}

void Explorer::ShowAll()
{
    if (!m_Selection.IsEmpty())
    {
        m_Camera.ShowWhole();
    }
    m_Selection = {};
}

void Explorer::GoBack()
{
    if (m_Selection.kind == Selection::Kind::Part && m_Selection.topic >= 0)
    {
        ChooseTopic(m_Selection.topic);
    }
    else
    {
        ShowAll();
    }
}

void Explorer::TurnTo(Side side)
{
    if (side == m_Side)
    {
        return;
    }
    if ((side == Side::Back) != (m_Side == Side::Back))
    {
        m_Camera.TurnOver();
    }
    m_Side = side;
    m_LightWaits = !m_Selection.IsEmpty();
}

void Explorer::Zoom(int steps, Point screen)
{
    if (m_Map)
    {
        m_Camera.Zoom(steps, screen, m_Map->View().FromScreen(screen));
    }
}

// ----------------------------------------------------------------------------
// The map
// ----------------------------------------------------------------------------

void Explorer::MoveMap(float seconds)
{
    const Point middle = ChangeSide(MoveMiddle(seconds), seconds);
    m_Map->Look(middle, m_Camera.Scale());
    m_Map->GoTo(m_Camera.GoalScale());
    if (m_LightWaits && m_Map->View().side == m_Side)
    {
        m_LightWaits = false;
        LightWires();
    }
    m_Dark = Toward(m_Dark, m_Selection.IsEmpty() ? 0.0f : 1.0f, seconds, 7.0f, 0.004f);
    m_Map->Darken(m_Dark);
    if (m_Selection.IsEmpty() && !m_Map->IsUnlit())
    {
        m_Map->Unlight();
    }
    for (size_t i = 0; i < m_LayerShares.size(); ++i)
    {
        m_LayerShares[i] = Toward(m_LayerShares[i], m_LayersOn[i] ? 1.0f : 0.0f, seconds, 7.0f, 0.004f);
    }
    m_Map->ShowLayers(m_LayerShares);
    m_Map->Animate(seconds);
}

Point Explorer::MoveMiddle(float seconds)
{
    const Point moved = { m_Pointer.at.x - m_Pointer.last.x, m_Pointer.at.y - m_Pointer.last.y };
    if (m_Pointer.isDown)
    {
        m_Pointer.dragged += std::fabs(moved.x) + std::fabs(moved.y);
        m_Pointer.last = m_Pointer.at;
    }
    if (m_Pinched)
    {
        return m_Camera.Goal();
    }
    if (m_Pointer.IsDragging() && !m_Pointer.pressedOn && m_Pointer.at.x < m_Layout.map.width + kDragRoom &&
        m_Pointer.at.y < m_Layout.map.height + kDragRoom)
    {
        return m_Camera.Drag(moved, seconds);
    }
    return m_Camera.Move(m_Map->View().middle, seconds);
}

Point Explorer::ChangeSide(Point middle, float seconds)
{
    const Side shown = m_Map->View().side;
    if (shown == m_Side)
    {
        // It comes once the light of before is off it.
        if (m_Map->IsClean())
        {
            m_Seen = std::min(1.0f, m_Seen + seconds / kComeSeconds);
        }
        m_Map->Show(shown, Smooth(m_Seen));
        return middle;
    }
    m_Seen = std::max(0.0f, m_Seen - seconds / kLeaveSeconds);
    if (m_Seen > 0.0f)
    {
        // Still while it goes.
        m_Map->Show(shown, Smooth(m_Seen));
        return m_Map->View().middle;
    }
    m_Map->Unlight();
    m_Map->Show(m_Side, 0.0f);
    return m_Camera.Goal();
}

void Explorer::LightWires()
{
    PlaceLight();
    m_Map->Light({ .nets = m_Selection.nets,
                   .groundTracks = m_Selection.groundTracks,
                   .isThrough = m_Selection.kind != Selection::Kind::Ground },
                 m_Selection.named, m_Camera.Goal(), m_Camera.GoalScale());
}

void Explorer::PlaceLight()
{
    const Selection::Kind kind = m_Selection.kind;
    if (kind == Selection::Kind::Part || kind == Selection::Kind::Topic)
    {
        const Box box = m_Map->View().BoxOf(kBoardParts[m_Selection.parts.front()]);
        m_Map->SpreadFrom(box.Middle(), std::min(box.Width(), box.Height()) * 0.3f);
    }
    else if (m_Selection.topic < 0 && m_ClickedSide == m_Side)
    {
        m_Map->SpreadFrom(m_Clicked, 0.0f);
    }
    else
    {
        m_Map->SpreadFrom(m_Camera.Goal(), 0.0f);
    }
}

// ----------------------------------------------------------------------------
// What is under the pointer
// ----------------------------------------------------------------------------

bool Explorer::IsGroundUnderPointer() const
{
    const int net = m_Map->NetAt(m_Pointer.at);
    return net >= kBoardGround || (net < 0 && m_Map->IsGroundAt(m_Pointer.at));
}

int Explorer::FindHovered()
{
    if (!m_Pointer.isSeen || m_IsTouring || m_Pointer.isDown || !IsOnMap(m_Pointer.at) || m_Seen < 1.0f ||
        m_Panel.ButtonAt(m_Pointer.at))
    {
        return kNothing;
    }
    if (const int part = m_Map->View().PartAt(m_Pointer.at); part >= 0)
    {
        return m_Labels.IsNamed(part) ? kNothing : part;
    }
    if (m_Selection.kind == Selection::Kind::Ground)
    {
        return kNothing;
    }
    const GroundLook look = { m_Pointer.at, m_Map->View().middle, m_Map->View().scale };
    if (look != m_GroundLook)
    {
        m_GroundLook = look;
        m_IsOnGround = IsGroundUnderPointer();
    }
    return m_IsOnGround ? kGround : kNothing;
}

void Explorer::ShowTip()
{
    if (!m_Tip.IsFound())
    {
        return;
    }
    // In pixels: beside the pointer, and not past the map's edges.
    constexpr Point kBeside = { 20.0f, -22.0f };
    constexpr float kLeftRoom = 6.0f;
    constexpr float kRightRoom = 10.0f;
    constexpr float kTopRoom = 18.0f;
    const int hovered = FindHovered();
    if (hovered != kNothing)
    {
        m_Tip.SetText(hovered == kGround ? "Ground" : kBoardParts[static_cast<size_t>(hovered)].title);
    }
    m_Tip.Show(hovered != kNothing);
    const float half = m_Tip.Width() * 0.5f;
    const float x =
        std::clamp(m_Pointer.at.x + kBeside.x + half, half + kLeftRoom, m_Layout.map.width - kRightRoom - half);
    m_Tip.MoveTo({ std::round(x), std::round(std::max(m_Pointer.at.y + kBeside.y, kTopRoom)) });
}
