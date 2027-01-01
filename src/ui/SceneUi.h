#pragma once

#include "Geometry.h"

#include <deki/Color.h>

#include <cstdint>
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

/// Puts an object's middle at a place on the screen.
void PutAt(Deki::Object* object, Point screen);
// These only touch what changes, so that nothing is drawn again for it.
void Activate(Deki::Object* object, bool isActive);
void SetColour(Deki2D::ShapeComponent* shape, const Deki::Color& colour);
void SetColour(Deki2D::TextComponent* text, const Deki::Color& colour);

Deki::Color Mix(const Deki::Color& a, const Deki::Color& b, float share);
