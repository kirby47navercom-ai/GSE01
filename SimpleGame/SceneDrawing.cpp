#include "stdafx.h"
#include "SceneDrawing.h"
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

ScenePainter::ScenePainter(SceneContext& context)
    : game(context.game), renderer(context.renderer), heroineSprite(context.heroineSprite),
      useCharacterArt(context.useCharacterArt)
{
}

Point ScenePainter::Screen(Vec world, float height)
{
    const Vec d = world - game.camera;
    return {640 + d.x + .28f * d.y, 360 + .52f * d.y - height};
}

void ScenePainter::Ground(Vec center, float w, float d, Color color, float height)
{
    renderer->Quad(Screen(center + Vec{-w / 2, -d / 2}, height),
        Screen(center + Vec{w / 2, -d / 2}, height),
        Screen(center + Vec{w / 2, d / 2}, height),
        Screen(center + Vec{-w / 2, d / 2}, height),
        color);
}

void ScenePainter::GroundLine(Vec a, Vec b, float width, Color color, float height)
{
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
    renderer->Rect(x, y, w, h, {.025f, .038f, .062f, .95f});
    renderer->Rect(x, y, 3, h, accent);
    renderer->Rect(x + 3, y, w - 3, 1, Alpha(accent, .25f));
}

void ScenePainter::Person(Vec pos, Color color, float phase, Vec facing, bool player, bool inherited)
{
    const Point p = Screen(pos);
    const float stride = std::sin(phase) * 4;
    renderer->Ellipse(p.x, p.y + 2, 20, 7, {0, 0, 0, .38f});
    if (player)
    {
        Ring(pos, 24, Alpha(Cyan, .5f));
    }
    if (useCharacterArt && heroineSprite.texture && (player || inherited))
    {
        const float height = 108, width = height * heroineSprite.width / heroineSprite.height;
        const float bob = player ? std::abs(std::sin(phase)) * 1.6f : 0;
        const Color tint =
            inherited ? Color{.6f + color.r * .4f, .6f + color.g * .4f, .6f + color.b * .4f, .88f} : Color{1, 1, 1, 1};
        if (inherited)
        {
            Ring(pos, 24, Alpha(Emissive(color), .45f));
        }
        renderer->Image(heroineSprite, p.x - width / 2, p.y - height - bob, width, height, tint, facing.x < 0, .35f);
        if (player && game.invulnerable > 0)
        {
            Ring(pos, 28, Alpha(Emissive(White), .6f));
        }
        return;
    }
    renderer->Line({p.x - 7, p.y - 17}, {p.x - 9 - stride, p.y}, 6, {.065f, .085f, .13f, 1});
    renderer->Line({p.x + 7, p.y - 17}, {p.x + 9 + stride, p.y}, 6, {.065f, .085f, .13f, 1});
    renderer->Quad(
        {p.x - 11, p.y - 43}, {p.x + 11, p.y - 43}, {p.x + 16, p.y - 15}, {p.x - 16, p.y - 15}, {.08f, .13f, .18f, 1});
    renderer->Rect(p.x - 11, p.y - 40, 5, 22, Emissive(color));
    renderer->Rect(p.x + 7, p.y - 40, 4, 22, Alpha(Emissive(color), .65f));
    renderer->Ellipse(p.x, p.y - 51, 9, 11, {.13f, .19f, .24f, 1});
    renderer->Rect(p.x - 7, p.y - 54, 14, 4, Emissive(color));
    renderer->Line({p.x + 10, p.y - 34}, {p.x + 19 + facing.x * 6, p.y - 27 + facing.y * 3}, 5, {.14f, .2f, .26f, 1});
    renderer->Line({p.x + 19 + facing.x * 6, p.y - 27 + facing.y * 3},
        {p.x + 19 + facing.x * 29, p.y - 27 + facing.y * 15},
        3,
        Emissive(color));
}
