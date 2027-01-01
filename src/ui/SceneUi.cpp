#include "ui/SceneUi.h"

#include "Screen.h"

#include "deki-2d/ShapeComponent.h"
#include "deki-2d/TextComponent.h"

#include <deki/Object.h>
#include <deki/Scene.h>

#include <string>

Deki::Object* FindObject(Deki::Scene* scene, std::string_view name)
{
    return scene ? scene->FindDekiObject(std::string(name)) : nullptr;
}

Deki2D::TextComponent* FindText(Deki::Scene* scene, std::string_view name)
{
    Deki::Object* const object = FindObject(scene, name);
    return object ? object->GetComponent<Deki2D::TextComponent>() : nullptr;
}

Deki2D::ShapeComponent* FindShape(Deki::Scene* scene, std::string_view name)
{
    Deki::Object* const object = FindObject(scene, name);
    return object ? object->GetComponent<Deki2D::ShapeComponent>() : nullptr;
}

void PutAt(Deki::Object* object, Point screen)
{
    if (object)
    {
        object->SetX((screen.x - kScreenWidth * 0.5f) / kPixelsPerMeter);
        object->SetY((kScreenHeight * 0.5f - screen.y) / kPixelsPerMeter);
    }
}

void Activate(Deki::Object* object, bool isActive)
{
    if (object && object->IsActive() != isActive)
    {
        object->SetActive(isActive);
    }
}

void SetColour(Deki2D::ShapeComponent* shape, const Deki::Color& colour)
{
    if (shape && !(shape->color == colour))
    {
        shape->color = colour;
    }
}

void SetColour(Deki2D::TextComponent* text, const Deki::Color& colour)
{
    if (text && !(text->color == colour))
    {
        text->SetColor(colour);
    }
}

Deki::Color Mix(const Deki::Color& a, const Deki::Color& b, float share)
{
    const auto mix = [share](uint8_t x, uint8_t y) { return static_cast<uint8_t>(x + (y - x) * share + 0.5f); };
    return { mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a) };
}
