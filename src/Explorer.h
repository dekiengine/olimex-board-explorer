#pragma once

#include "Geometry.h"
#include "Layout.h"
#include "Selection.h"
#include "map/MapCamera.h"
#include "map/MapView.h"
#include "map/WirePaths.h"
#include "ui/MapLabels.h"
#include "ui/Panel.h"

#include <deki/Component.h>
#include <deki/reflection/Property.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>

class BoardMap;
namespace DekiInput
{
struct InputEvent;
}

/// The explorer around the map: what is chosen with the mouse and the keyboard
/// is lit on the map and told in the panel. Left alone it goes through the
/// topics itself.
DEKI_CATEGORY("App")
DEKI_DESCRIPTION("Teaches the board: topics, parts and wires on the map.")
class Explorer : public Deki::Component
{
public:
    ~Explorer() override;

    DEKI_EXPORT
    DEKI_TOOLTIP("Seconds without the mouse or the keyboard before it goes through the topics by itself.")
    float idleSeconds = 45.0f;
    DEKI_EXPORT
    DEKI_TOOLTIP("Seconds it stays at each topic then.")
    float topicSeconds = 10.0f;
    DEKI_EXPORT
    DEKI_TOOLTIP("What to show at the start: a topic's name, a part's, 'copper', or empty for the board.")
    std::string showFirst;

    void Start() override;
    void Update() override;

private:
    // The mouse, or a finger.
    struct Pointer
    {
        Point at;
        // Where it was when the map last moved with it.
        Point last;
        // How far it went since it was pressed, in pixels.
        float dragged = 0.0f;
        bool isDown = false;
        // Shown once it moved; a finger never is.
        bool isSeen = false;
        bool isFinger = false;
        // The button it was pressed on, or null for the map.
        const Button* pressedOn = nullptr;

        bool IsDragging() const;
    };
    // Where the ground was last looked for, which takes a while.
    struct GroundLook
    {
        Point pointer;
        Point middle;
        float scale = 0.0f;

        bool operator==(const GroundLook&) const = default;
    };

    /// Lays everything out for the screen, if that is another than before.
    void FitScreen();
    void OnInput(const DekiInput::InputEvent& event);
    void OnPress();
    void OnRelease();
    /// Two fingers on the map zoom and move it.
    void OnPinch(const DekiInput::InputEvent& event, Point middle);
    void OnKey(uint32_t key);
    void Press(const Button& button);
    void ClickMap();
    bool IsOnMap(Point screen) const;

    /// Lights it, tells about it and goes to it.
    void Choose(Selection selection);
    /// Goes to what is chosen.
    void GoToSelection();
    void ChooseTopic(int topic);
    void ShowFirst();
    void ShowAll();
    /// From a part back to the topic it was reached from, or to the board.
    void GoBack();
    void TurnTo(Side side);
    void Zoom(int steps, Point screen);

    void Tour(float seconds);
    void MoveMap(float seconds);
    /// Where the map's middle goes this frame: dragged, or on its own way.
    Point MoveMiddle(float seconds);
    /// Another side: this picture goes, the other comes. `middle`: as MoveMiddle
    /// has it. What comes back is where it is meanwhile.
    Point ChangeSide(Point middle, float seconds);
    void LightWires();
    /// Where the light in the wires starts.
    WireSource LightSource() const;

    /// The part under the pointer that has no name on the map yet, kGround or kNothing.
    int FindHovered();
    bool IsGroundUnderPointer() const;
    void ShowTip();

    static constexpr int kNothing = -1;
    static constexpr int kGround = -2;

    Layout m_Layout;
    Deki::Object* m_View = nullptr;
    BoardMap* m_Map = nullptr;
    MapCamera m_Camera;
    Panel m_Panel;
    MapLabels m_Labels;
    Label m_Tip;
    Deki::Object* m_PointerObject = nullptr;
    size_t m_Listener = 0;

    Selection m_Selection;
    // The selection is not lit yet: its side does not show.
    bool m_LightWaits = false;
    // The place on the map that was clicked, for a wire's light to start there.
    Point m_Clicked;
    Side m_ClickedSide = Side::Front;

    // The side to show, which is not the map's until that one has gone.
    Side m_Side = Side::Front;
    // How much of the map shows, and how dark it is, 0 to 1.
    float m_Seen = 1.0f;
    float m_Dark = 0.0f;
    std::array<bool, kCopperLayers> m_LayersOn = { true, true, true, true };
    LayerShares m_LayerShares = { 1.0f, 1.0f, 1.0f, 1.0f };

    Pointer m_Pointer;
    // The middle between two fingers, while they are on the map.
    std::optional<Point> m_Pinched;
    std::optional<GroundLook> m_GroundLook;
    bool m_IsOnGround = false;

    // Frames drawn before the pictures are unpacked.
    int m_Waited = 0;
    float m_Idle = 0.0f;
    // What is left of a topic's time in the tour.
    float m_TourTime = 0.0f;
    bool m_IsTouring = false;
};
