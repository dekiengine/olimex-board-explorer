#pragma once

#include "Geometry.h"
#include "Layout.h"
#include "Selection.h"
#include "map/MapView.h"
#include "ui/CompactPanel.h"
#include "ui/SceneUi.h"

#include <array>
#include <cstdint>
#include <span>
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
    // On the screen, in points, and where the scene has it.
    Box box = {};
    Box home = {};
    // Its text, where the scene has that.
    int fontSize = 0;
    float textWidth = 0.0f;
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
        // How much larger than the whole board the map is.
        float times;
        // The one under the pointer, or null.
        const Button* hovered;
    };

    /// Finds its objects in the scene.
    void Find(Deki::Scene* scene);
    /// Puts everything where a layout has it. What is said about a selection
    /// is to be shown again then.
    void Arrange(const Layout& layout);
    /// Fills in what is said about a selection.
    void Show(const Selection& selection);
    /// Each frame.
    void Animate(const State& state, float seconds);
    /// The button at a place on the screen, or null.
    const Button* ButtonAt(Point screen) const;

private:
    void AddButton(Deki::Scene* scene, Button::Kind kind, int index, const std::string& name);
    void ArrangeWide();
    void ArrangeCompact();
    void ShowItems(const Selection& selection, std::span<const Box> places, bool hasNotes);
    std::vector<Box> WidePlaces(const Selection& selection) const;
    static void Update(Button& button, const State& state);
    static void Paint(Button& button, bool isHovered, float seconds);

    Layout m_Layout;
    std::vector<Button> m_Buttons;
    Deki::Object* m_List = nullptr;
    Deki::Object* m_Detail = nullptr;
    Deki::Object* m_LayerBar = nullptr;
    Fitted m_Back;
    Fitted m_Edge;
    Fitted m_Brand;
    Fitted m_BrandSub;
    Fitted m_Hint;
    Fitted m_Foot;
    // The keys and what they do, which a phone has not.
    std::vector<Fitted> m_Keys;
    Fitted m_Title;
    Fitted m_Text;
    Fitted m_Facts;
    Fitted m_Mark;
    Fitted m_ZoomBack;
    Fitted m_ZoomText;
    // Under each item's name.
    std::array<Deki2D::TextComponent*, kPanelItems> m_ItemNotes = {};
};
