#pragma once

#include "Geometry.h"

#include <deki/Color.h>

#include <cstdint>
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

// The scene's objects (tools/explorer.py), found by name, in the pixels they
// were laid out in. What is not in the scene is null, and leaving that alone
// is fine for all of these.

Deki::Object* FindObject(Deki::Scene* scene, std::string_view name);
Deki2D::TextComponent* FindText(Deki::Scene* scene, std::string_view name);
Deki2D::ShapeComponent* FindShape(Deki::Scene* scene, std::string_view name);

/// Puts an object's middle at a place on the screen, or, where it is on another
/// (a button's text), so far from that one's middle.
void PutAt(Deki::Object* object, Point screen);
void PutFromParent(Deki::Object* object, Point away);

/// A text or a shape of the scene that also goes to other places than its own.
class Fitted
{
public:
    void Find(Deki::Scene* scene, const std::string& name);
    Deki::Object* Object() const { return m_Object; }
    Deki2D::TextComponent* Text() const { return m_Text; }
    Deki2D::ShapeComponent* Shape() const { return m_Shape; }

    /// Fills a box on the screen. `fontSize` 0: the scene's.
    void Fill(const Box& box, int fontSize = 0);
    /// Back to where the scene has it, moved by `by`.
    void Restore(Point by = {});

private:
    Deki::Object* m_Object = nullptr;
    Deki2D::TextComponent* m_Text = nullptr;
    Deki2D::ShapeComponent* m_Shape = nullptr;
    Box m_Home;
    int m_FontSize = 0;
};
// These only touch what changes, so that nothing is drawn again for it.
void Activate(Deki::Object* object, bool isActive);
void SetColour(Deki2D::ShapeComponent* shape, const Deki::Color& colour);
void SetColour(Deki2D::TextComponent* text, const Deki::Color& colour);

Deki::Color Mix(const Deki::Color& a, const Deki::Color& b, float share);
