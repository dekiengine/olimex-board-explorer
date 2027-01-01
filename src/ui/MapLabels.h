#pragma once

#include "Geometry.h"
#include "map/MapView.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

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

/// A text on a background as wide as it.
class Label
{
public:
    void Find(Deki::Scene* scene, const std::string& name);
    bool IsFound() const { return m_Object && m_Back && m_Text; }
    bool IsShown() const;
    void Show(bool isShown);
    void SetText(std::string_view text);
    void MoveTo(Point screen);
    /// In pixels. The text's own width is only known once it was drawn: about
    /// right until then.
    float Width();

private:
    Deki::Object* m_Object = nullptr;
    Deki2D::ShapeComponent* m_Back = nullptr;
    Deki2D::TextComponent* m_Text = nullptr;
    std::string m_Shown;
    float m_Width = 0.0f;
    bool m_IsWidthKnown = false;
};

/// The names beside the parts that are chosen.
class MapLabels
{
public:
    void Find(Deki::Scene* scene);
    /// Puts the names where they are free, each frame. Those of no part, on
    /// the other side or with no room are not shown.
    void Show(std::span<const uint16_t> parts, const MapView& view);
    /// Whether a part has its name on the map now.
    bool IsNamed(int part) const;

private:
    struct Name
    {
        Label label;
        int part = -1;
    };
    static constexpr size_t kCount = 6;

    std::array<Name, kCount> m_Names;
};
