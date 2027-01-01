#pragma once

#include "Geometry.h"
#include "Selection.h"
#include "map/MapView.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace Deki
{
class Object;
class Scene;
}  // namespace Deki
namespace Deki2D
{
class ShapeComponent;
class TextComponent;
}  // namespace Deki2D

/// Something to press: a rounded box with a text on it.
struct Button
{
    enum class Kind : uint8_t
    {
        Topic,
        // A part the selection goes on to.
        Item,
        Back,
        // A side of the board.
        Side,
        // A layer of copper, on or off.
        Layer,
        ZoomIn,
        ZoomOut,
    };

    Kind kind;
    // Which topic, item, side or layer.
    int index;
    Deki::Object* object = nullptr;
    Deki2D::ShapeComponent* back = nullptr;
    Deki2D::TextComponent* text = nullptr;
    // On the screen, in pixels.
    Box box = {};
    // Lit under the pointer, 0 to 1.
    float glow = 0.0f;
    bool isShown = true;
    bool isChosen = false;
};

/// The panel beside the map, which has the topics or what is said about what
/// is chosen, and the buttons on the map.
class Panel
{
public:
    /// What the buttons show.
    struct State
    {
        const Selection& selection;
        Side side;
        const std::array<bool, kCopperLayers>& layersOn;
        int size;
        // The one under the pointer, or null.
        const Button* hovered;
    };

    /// Finds its objects in the scene.
    void Find(Deki::Scene* scene);
    /// Fills in what is said about a selection.
    void Show(const Selection& selection);
    /// Each frame.
    void Animate(const State& state, float seconds);
    /// The button at a place on the screen, or null.
    const Button* ButtonAt(Point screen) const;

private:
    static constexpr int kItems = 6;

    void AddButton(Deki::Scene* scene, Button::Kind kind, int index, const std::string& name);
    static void Update(Button& button, const State& state);
    static void Paint(Button& button, bool isHovered, float seconds);

    std::vector<Button> m_Buttons;
    Deki::Object* m_List = nullptr;
    Deki::Object* m_Detail = nullptr;
    Deki::Object* m_LayerBar = nullptr;
    Deki2D::TextComponent* m_Title = nullptr;
    Deki2D::TextComponent* m_Text = nullptr;
    Deki2D::TextComponent* m_Facts = nullptr;
    Deki2D::ShapeComponent* m_Mark = nullptr;
    Deki2D::TextComponent* m_ZoomText = nullptr;
    // Under each item's name.
    std::array<Deki2D::TextComponent*, kItems> m_ItemNotes = {};
};
