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

void PutFromParent(Deki::Object* object, Point away)
{
    if (object)
    {
        object->SetX(away.x / kPixelsPerMeter);
        object->SetY(-away.y / kPixelsPerMeter);
    }
}

void Fitted::Find(Deki::Scene* scene, const std::string& name)
{
    m_Object = FindObject(scene, name);
    m_Text = FindText(scene, name);
    m_Shape = FindShape(scene, name);
    if (!m_Object)
    {
        return;
    }
    const float width = (m_Text ? m_Text->width : m_Shape ? m_Shape->width : 0.0f) * kPixelsPerMeter;
    const float height = (m_Text ? m_Text->height : m_Shape ? m_Shape->height : 0.0f) * kPixelsPerMeter;
    const float left = kScreenWidth * 0.5f + m_Object->GetX() * kPixelsPerMeter - width * 0.5f;
    const float top = kScreenHeight * 0.5f - m_Object->GetY() * kPixelsPerMeter - height * 0.5f;
    m_Home = { left, top, left + width, top + height };
    m_FontSize = m_Text ? m_Text->fontSize : 0;
}

void Fitted::Fill(const Box& box, int fontSize)
{
    PutAt(m_Object, box.Middle());
    if (m_Text)
    {
        m_Text->width = box.Width() / kPixelsPerMeter;
        m_Text->height = box.Height() / kPixelsPerMeter;
        m_Text->SetFontSize(fontSize > 0 ? fontSize : m_FontSize);
    }
    if (m_Shape)
    {
        m_Shape->width = box.Width() / kPixelsPerMeter;
        m_Shape->height = box.Height() / kPixelsPerMeter;
    }
}

void Fitted::Restore(Point by)
{
    Fill({ m_Home.left + by.x, m_Home.top + by.y, m_Home.right + by.x, m_Home.bottom + by.y });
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
