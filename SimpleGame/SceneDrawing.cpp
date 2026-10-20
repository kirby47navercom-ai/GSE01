#include "stdafx.h"
#include "SceneDrawing.h"
#include "WorldPresentation.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace SceneStyle
{
    Color Alpha(Color c, float a)
    {
        c.a = a;
        return c;
    }

    Color Emissive(Color c, float intensity)
    {
        c.emission = intensity;
        return c;
    }

    std::wstring Decimal(float value)
    {
        std::wostringstream text;
        text << std::fixed << std::setprecision(2) << value;
        return text.str();
    }

    Color DropColor(DropKind kind)
    {
        switch (kind)
        {
        case DropKind::Weapon:
            return Gold;
        case DropKind::Heal:
            return Green;
        case DropKind::Magnet:
            return Violet;
        default:
            return Cyan;
        }
    }

}

using namespace SceneStyle;

void UIStyle::Text(Renderer* r, float x, float y, const std::wstring& text, int size, Color color, int width)
{
    r->Text(x + 1, y + 1, text, Alpha(Background, color.a * .85f), size, width);
    r->Text(x, y, text, color, size, width);
}

void UIStyle::Meter(Renderer* r, float x, float y, float width, float ratio, Color color, float height)
{
    const float fill = width * std::clamp(ratio, 0.f, 1.f);
    r->Quad({x + 3, y}, {x + width, y}, {x + width - 3, y + height}, {x, y + height}, Alpha(Surface, .95f));
    if (fill > 3)
    {
        r->Quad({x + 3, y}, {x + fill, y}, {x + fill - 3, y + height}, {x, y + height}, color);
    }
    r->Line({x, y + height + 2}, {x + width, y + height + 2}, 1, Rule);
}

void UIStyle::Nameplate(Renderer* r, Point anchor, const std::wstring& name, const std::wstring& detail)
{
    const float x = std::clamp(anchor.x - 110, 16.f, 1044.f);
    const float y = std::clamp(anchor.y - 58, 16.f, 646.f);
    r->Quad({x + 7, y}, {x + 220, y}, {x + 220, y + 50}, {x, y + 50}, Surface);
    r->Quad({x, y + 50}, {x + 220, y + 50}, {x + 213, y + 58}, {x, y + 58}, Surface);
    r->Line({x, y + 7}, {x + 7, y}, 1, Accent);
    r->Line({x + 7, y}, {x + 72, y}, 1, Rule);
    r->Line({x + 220, y + 50}, {x + 213, y + 58}, 1, Accent);
    Text(r, x + 12, y + 5, name.size() > 10 ? name.substr(0, 9) + L"…" : name, 18, Paper, 196);
    Text(r, x + 12, y + 33, detail, 16, Secondary, 196);
}

ScenePainter::ScenePainter(SceneContext& context)
    : game(context.game), renderer(context.renderer), heroineSprite(context.heroineSprite),
      residentSprites(context.residentSprites), useCharacterArt(context.useCharacterArt)
{
}

Point ScenePainter::Screen(Vec world, float height)
{
    if (renderer && renderer->Is3DReady())
    {
        return renderer->Project3D(world.x, world.y, height);
    }
    const Vec d = world - game.camera;
    return {640 + d.x + .28f * d.y, 360 + .52f * d.y - height};
}

void ScenePainter::Ground(Vec center, float w, float d, Color color, float height)
{
    if (renderer->InWorld3D())
    {
        renderer->Shape3D(World3D::Primitive::Box, {center.x, height - .5f, center.y}, {w, 1, d}, color);
        return;
    }
    renderer->Quad(Screen(center + Vec{-w / 2, -d / 2}, height),
        Screen(center + Vec{w / 2, -d / 2}, height),
        Screen(center + Vec{w / 2, d / 2}, height),
        Screen(center + Vec{-w / 2, d / 2}, height),
        color);
}

void ScenePainter::GroundLine(Vec a, Vec b, float width, Color color, float height)
{
    if (renderer->InWorld3D())
    {
        renderer->Beam3D({a.x, height + .7f, a.y}, {b.x, height + .7f, b.y}, width, color);
        return;
    }
    renderer->Line(Screen(a, height), Screen(b, height), width, color);
}

void ScenePainter::Ring(Vec center, float radius, Color color, float width)
{
    for (int i = 0; i < 32; ++i)
    {
        const float a = i * 6.2831853f / 32, b = (i + 1) * 6.2831853f / 32;
        GroundLine(center + Vec{std::cos(a), std::sin(a)} * radius,
            center + Vec{std::cos(b), std::sin(b)} * radius,
            width,
            color);
    }
}

void ScenePainter::PanelBox(float x, float y, float w, float h, Color accent)
{
    const Color brass{.72f, .61f, .40f, .8f};
    const float cut = 10;
    renderer->Quad({x + cut, y}, {x + w - cut, y}, {x + w, y + cut}, {x, y + cut}, {.10f, .085f, .15f, .96f});
    renderer->Rect(x, y + cut, w, h - cut * 2, {.065f, .055f, .105f, .96f});
    renderer->Quad(
        {x, y + h - cut}, {x + w, y + h - cut}, {x + w - cut, y + h}, {x + cut, y + h}, {.065f, .055f, .105f, .96f});
    renderer->Line({x + cut, y}, {x + w - cut, y}, 1, brass);
    renderer->Line({x + cut, y + h}, {x + w - cut, y + h}, 1, Alpha(brass, .4f));
    for (const float edge : {x, x + w})
    {
        const float direction = edge == x ? 1.f : -1.f;
        renderer->Line({edge + cut * direction, y}, {edge, y + cut}, 1, brass);
        renderer->Line({edge, y + cut}, {edge, y + h - cut}, 1, Alpha(brass, .3f));
        renderer->Line({edge, y + h - cut}, {edge + cut * direction, y + h}, 1, brass);
        renderer->Line({edge + 5 * direction, y + 15}, {edge + 5 * direction, y + 30}, 1, accent);
    }
}

void ScenePainter::Person(Vec pos,
    Color color,
    float phase,
    Vec facing,
    bool player,
    bool inherited,
    const Sprite* portrait,
    CharacterClip clip,
    int appearanceId)
{
    if (renderer->InWorld3D())
    {
        const float height = player || inherited ? WorldPresentation::HeroHeight : WorldPresentation::ResidentHeight;
        renderer->Human3D(pos.x,
            pos.y,
            height,
            facing.x,
            facing.y,
            phase,
            inherited ? Alpha(color, .7f) : color,
            player || inherited || portrait == &residentSprites[2] || portrait == &residentSprites[3],
            clip,
            appearanceId);
        if (player)
        {
            Ring(pos, 15, Alpha(Cyan, .45f));
        }
        return;
    }
    const Point p = Screen(pos);
    renderer->Ellipse(p.x, p.y + 2, 12, 4, {0, 0, 0, .32f});
    if (player)
    {
        Ring(pos, 15, Alpha(Cyan, .5f));
    }
    const Sprite& art = portrait ? *portrait : (player || inherited ? heroineSprite : residentSprites[3]);
    if (!art.texture)
    {
        renderer->Text(p.x - 40, p.y - 65, L"원화 누락", Red, 16, 100);
        return;
    }
    if ((player || inherited) && !useCharacterArt)
    {
        Ring(pos, 20, color);
        return;
    }
    const float height = player || inherited ? WorldPresentation::HeroHeight : WorldPresentation::ResidentHeight;
    const float width = height * art.width / art.height;
    const float bob = std::abs(std::sin(phase)) * .7f;
    Color tint = inherited ? Color{.78f, .80f, 1, .85f} : Color{1, 1, 1, 1};
    if (portrait && color.r > .85f && color.g > .85f)
    {
        tint = {1, .7f, .7f, 1};
    }
    renderer->Image(art, p.x - width / 2, p.y - height - bob, width, height, tint, facing.x < 0);
    if (inherited)
    {
        Ring(pos, 15, Alpha(color, .4f));
    }
    if (player && game.invulnerable > 0)
    {
        Ring(pos, 18, Alpha(White, .6f));
    }
}
