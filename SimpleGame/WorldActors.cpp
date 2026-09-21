#include "stdafx.h"
#include "WorldActors.h"
#include "SceneDrawing.h"

using namespace SceneStyle;

void GroundActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    auto& game = context.game;
    const Vec base = WorldPosition();
    const float tint = (hash % 4) * .008f;
    paint.Ground(base + Vec{320, 320},
        640,
        640,
        game.dream ? Color{.065f + tint, .052f, .11f + tint, 1} : Color{.045f, .075f + tint, .095f + tint, 1});
    paint.Ground(base + Vec{320, 420}, 640, 215, {.032f, .047f, .067f, 1});
    paint.Ground(base + Vec{350, 320}, 95, 640, {.036f, .052f, .07f, 1});
    for (int i = 0; i <= 640; i += 80)
    {
        paint.GroundLine(base + Vec{float(i), 0}, base + Vec{float(i), 640}, 1, {.13f, .22f, .27f, .18f});
        paint.GroundLine(base + Vec{0, float(i)}, base + Vec{640, float(i)}, 1, {.13f, .22f, .27f, .18f});
    }
    paint.GroundLine(base + Vec{0, 303}, base + Vec{640, 303}, 3, Alpha(Emissive(game.dream ? Violet : Cyan), .5f));
    paint.GroundLine(base + Vec{0, 535}, base + Vec{640, 535}, 2, Alpha(Cyan, .22f));
    for (int i = 0; i < 8; ++i)
    {
        paint.Ground(base + Vec{30.f + i * 80, 422}, 32, 3, {.4f, .48f, .42f, .35f});
    }
}

void BuildingActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    const auto& game = context.game;
    auto* renderer = context.renderer;
    Obstacle b = shape;
    b.center = WorldPosition();
    const Color neon = sanctuary ? (game.rescued ? Gold : Muted) : (game.dream ? Violet : Cyan);
    const Vec left = b.center + Vec{-b.w / 2, b.d / 2}, right = b.center + Vec{b.w / 2, b.d / 2};
    const Vec back = b.center + Vec{b.w / 2, -b.d / 2};
    const Point p = paint.Screen(b.center);
    if (p.x < -360 || p.x > 1580 || p.y < -160 || p.y > 1000)
    {
        return;
    }
    paint.Ground(b.center + Vec{30, 35}, b.w + 50, b.d + 60, {0, 0, 0, .22f});
    renderer->Quad(paint.Screen(right),
        paint.Screen(back),
        paint.Screen(back, b.height),
        paint.Screen(right, b.height),
        {.035f, .056f, .089f, 1});
    renderer->Quad(paint.Screen(left),
        paint.Screen(right),
        paint.Screen(right, b.height),
        paint.Screen(left, b.height),
        {.065f, .095f, .135f, 1});
    paint.Ground(b.center, b.w, b.d, {.105f, .15f, .195f, 1}, b.height);
    paint.GroundLine(left, right, 3, Emissive(neon), b.height);
    paint.GroundLine(right, back, 2, Alpha(Emissive(neon), .6f), b.height);
    for (int row = 0; row < 3; ++row)
    {
        for (int col = 0; col < 5; ++col)
        {
            const Vec at = left + Vec{18.f + col * (b.w - 36) / 5, 0};
            const Point window = paint.Screen(at, 24.f + row * 26);
            renderer->Rect(window.x, window.y, 12, 10, Alpha(Emissive(neon), (col + row) % 3 ? .45f : .13f));
        }
    }
    paint.Ground(b.center + Vec{0, -10}, b.w * .4f, b.d * .4f, {.05f, .075f, .105f, 1}, b.height + 4);
    const Point aerial = paint.Screen(b.center + Vec{20, -15}, b.height + 8);
    renderer->Line(aerial, {aerial.x, aerial.y - 28}, 2, Muted);
    renderer->Ellipse(aerial.x, aerial.y - 28, 3, 3, Emissive(neon));
    if (sanctuary)
    {
        const Point door = paint.Screen(b.center + Vec{0, b.d / 2});
        renderer->Rect(door.x - 16, door.y - 45, 32, 45, {.02f, .035f, .045f, 1});
        renderer->Rect(door.x - 13, door.y - 41, 26, 37, Alpha(Emissive(neon, game.rescued ? 6.f : 1.f), .6f));
        renderer->Text(door.x - 55, door.y - b.height + 7, L"마지막 불빛", neon, 19);
    }
}

void CacheActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    const auto& game = context.game;
    auto* renderer = context.renderer;
    const Vec pos = WorldPosition();
    const Point p = paint.Screen(pos);
    renderer->Ellipse(p.x, p.y + 3, 22, 8, {0, 0, 0, .28f});
    renderer->Rect(p.x - 14, p.y - 19, 28, 19, taken ? Color{.075f, .10f, .13f, 1} : Color{.07f, .25f, .29f, 1});
    renderer->Rect(p.x - 15, p.y - 22, 30, 5, taken ? Muted : Emissive(Cyan));
    if (!taken)
    {
        renderer->Rect(p.x - 2, p.y - 18, 4, 12, Emissive(Cyan));
        renderer->Ellipse(p.x, p.y - 37 + std::sin(game.clock * 2) * 3, 3, 3, Emissive(Cyan));
    }
}

void DroneActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    const auto& game = context.game;
    auto* renderer = context.renderer;
    Enemy e = state;
    e.pos = WorldPosition();
    const Point p = paint.Screen(e.pos);
    const float bob = std::sin(game.clock * 3 + e.pos.x) * 3;
    renderer->Ellipse(p.x, p.y + 3, 20, 7, {0, 0, 0, .4f});
    renderer->Line({p.x - 27, p.y - 27 + bob}, {p.x + 27, p.y - 27 + bob}, 4, Muted);
    renderer->Ellipse(p.x - 25, p.y - 27 + bob, 12, 4, Emissive(Red));
    renderer->Ellipse(p.x + 25, p.y - 27 + bob, 12, 4, Emissive(Red));
    renderer->Quad({p.x - 15, p.y - 37 + bob},
        {p.x + 15, p.y - 37 + bob},
        {p.x + 11, p.y - 17 + bob},
        {p.x - 11, p.y - 17 + bob},
        e.flash > 0 ? White : Color{.2f, .12f, .18f, 1});
    renderer->Rect(p.x - 6, p.y - 30 + bob, 12, 4, Emissive(Red));
    renderer->Rect(p.x - 20, p.y - 52, 40, 3, Ink);
    renderer->Rect(p.x - 20, p.y - 52, 40 * e.hp / 60.f, 3, Red);
}

void PlayerActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    const auto& game = context.game;
    auto* renderer = context.renderer;
    if (game.dash > 0)
    {
        const Point p = paint.Screen(WorldPosition());
        renderer->Line(paint.Screen(WorldPosition() - game.dashDirection * 85), p, 18, Alpha(Emissive(Cyan), .2f));
    }
    paint.Person(
        WorldPosition(), game.invulnerable > 0 ? White : Cyan, game.player.distance * .06f, game.player.facing, true);
    if (game.attack > 0)
    {
        renderer->Line(paint.Screen(WorldPosition(), 28),
            paint.Screen(WorldPosition() + game.shotDirection * 28, 28),
            4,
            Emissive(Cyan));
    }
}

void TerminalActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    auto* renderer = context.renderer;
    const Point p = paint.Screen(WorldPosition());
    renderer->Ellipse(p.x, p.y + 2, 42, 16, {0, 0, 0, .3f});
    renderer->Rect(p.x - 18, p.y - 65, 36, 65, {.09f, .09f, .17f, 1});
    renderer->Rect(p.x - 14, p.y - 60, 28, 28, Emissive(Violet));
    renderer->Rect(p.x - 9, p.y - 51, 18, 3, Ink);
    renderer->Rect(p.x - 9, p.y - 43, 12, 3, Ink);
    renderer->Text(p.x - 45, p.y - 90, L"등가교환", Violet, 17);
}

void CitizenActor::Draw(SceneContext& context) const
{
    ScenePainter(context).Person(WorldPosition(), context.game.rescued ? Gold : Muted, 0, {1, 0});
}

void EchoActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    const auto& game = context.game;
    auto* renderer = context.renderer;
    const auto& heroineSprite = context.heroineSprite;
    const bool useCharacterArt = context.useCharacterArt;
    const auto& e = state;
    Color color = e.role == Role::Guardian ? Green : e.role == Role::Hunter ? Red : Violet;
    if (game.secretFound)
    {
        paint.Ring(WorldPosition(), 27, Emissive(Gold));
    }
    paint.Person(WorldPosition(), color, e.phase * 3, e.memory.facing, false, true);
    const Point p = paint.Screen(WorldPosition());
    renderer->Text(p.x - 42,
        p.y - (useCharacterArt && heroineSprite.texture ? 132.f : 82.f),
        L"#" + std::to_wstring(e.memory.id) + L" " + RoleName(e.role),
        color,
        16);
}

void DropActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    const auto& game = context.game;
    auto* renderer = context.renderer;
    Drop drop = state;
    drop.pos = WorldPosition();
    const Point p = paint.Screen(drop.pos);
    const Color color = DropColor(drop.kind);
    const float y = p.y - 12 + std::sin(game.clock * 3 + drop.pos.x) * 2;
    renderer->Ellipse(p.x, p.y, 10, 4, {0, 0, 0, .3f});
    switch (drop.kind)
    {
    case DropKind::Soul:
        renderer->Quad({p.x, y - 7}, {p.x + 5, y}, {p.x, y + 7}, {p.x - 5, y}, Emissive(color));
        break;
    case DropKind::Weapon:
        renderer->Rect(p.x - 8, y - 4, 16, 8, Emissive(color));
        renderer->Rect(p.x - 2, y - 9, 4, 18, Emissive(color));
        break;
    case DropKind::Heal:
        renderer->Rect(p.x - 7, y - 7, 14, 14, {.05f, .16f, .12f, 1});
        renderer->Rect(p.x - 2, y - 6, 4, 12, Emissive(color));
        renderer->Rect(p.x - 6, y - 2, 12, 4, Emissive(color));
        break;
    case DropKind::Magnet:
        renderer->Line({p.x - 6, y - 7}, {p.x - 6, y + 5}, 4, Emissive(color));
        renderer->Line({p.x + 6, y - 7}, {p.x + 6, y + 5}, 4, Emissive(color));
        renderer->Line({p.x - 6, y + 5}, {p.x + 6, y + 5}, 4, Emissive(color));
        break;
    }
    if (Length(drop.pos - game.player.pos) < 110)
    {
        renderer->Text(p.x - 24, y - 28, DropName(drop.kind), color, 13);
    }
}

void BossActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    auto* renderer = context.renderer;
    Enemy boss = state;
    boss.pos = WorldPosition();
    const Point p = paint.Screen(boss.pos);
    renderer->Ellipse(p.x, p.y + 3, 48, 18, {0, 0, 0, .45f});
    renderer->Quad({p.x - 34, p.y - 68},
        {p.x + 34, p.y - 68},
        {p.x + 45, p.y - 16},
        {p.x - 45, p.y - 16},
        boss.flash > 0 ? White : Color{.18f, .08f, .13f, 1});
    renderer->Rect(p.x - 28, p.y - 56, 56, 10, Emissive(Red));
    renderer->Line({p.x - 50, p.y - 47}, {p.x - 34, p.y - 20}, 9, Emissive(Gold));
    renderer->Line({p.x + 50, p.y - 47}, {p.x + 34, p.y - 20}, 9, Emissive(Gold));
    renderer->Text(p.x - 64, p.y - 96, L"폐기장 감시자", Red, 19);
}

void ProjectileActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    context.renderer->Line(
        paint.Screen(WorldPosition() - direction * 13, 28), paint.Screen(WorldPosition(), 28), 4, Emissive(Cyan));
}

void RingActor::Draw(SceneContext& context) const
{
    ScenePainter(context).Ring(WorldPosition(), radius, color, width);
}

void TelegraphActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    const Point p = paint.Screen(WorldPosition());
    context.renderer->Ellipse(p.x, p.y, radius, radius * .52f, {.95f, .18f, .22f, .14f});
    paint.Ring(WorldPosition(), radius, Red, 3);
    paint.Ring(WorldPosition(), radius * progress, Gold, 2);
}

void SecretActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    const Point p = paint.Screen(WorldPosition(), 25);
    paint.Ring(WorldPosition(), 30, Emissive(Gold), 2);
    context.renderer->Text(p.x - 17, p.y - 16, L"XIII", Emissive(Gold), 22);
}

void RainActor::Draw(SceneContext& context) const
{
    const Vec p = WorldPosition();
    context.renderer->Line({p.x, p.y}, {p.x - 5, p.y + 17}, 1, Alpha(context.game.dream ? Violet : Muted, .14f));
}
