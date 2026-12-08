#include "stdafx.h"
#include "WorldActors.h"
#include "SceneDrawing.h"
#include "WorldPresentation.h"

using namespace SceneStyle;
using World3D::Primitive;

namespace
{
    const Color Stone{.48f, .43f, .40f, 1}, Brass{.66f, .49f, .25f, 1}, Roof{.18f, .23f, .28f, 1};

    void Shape(SceneContext& c, Primitive mesh, Vec p, float y, World3D::V3 size, Color color, float yaw = 0)
    {
        c.renderer->Shape3D(mesh, {p.x, y, p.y}, size, color, yaw);
    }

    void EnemyBody(SceneContext& c, Vec p, const Enemy& enemy, float height, const CharacterMotion& motion)
    {
        const Vec facing = motion.attackTime > 0 || motion.speed > 1.5f ? motion.facing : Unit(c.game.player.pos - p);
        const Color coat = enemy.flash > 0 ? Color{.65f, .24f, .25f, 1} : Color{.17f, .13f, .23f, 1};
        const char* species = height > WorldPresentation::MonsterHeight ? "bear" : "wolf";
        const float scale = height * .72f;
        if (c.renderer->Model3D(species, {p.x, 0, p.y}, {scale, scale, scale}, std::atan2(facing.x, facing.y),
                motion.speed > 1.5f ? "walk" : "idle", motion.speed > 1.5f ? motion.travel : c.game.clock,
                enemy.flash > 0 ? Color{1.5f, .7f, .7f, 1} : Color{1, 1, 1, 1}, motion.travel * 80)) return;
        c.renderer->Human3D(
            p.x, p.y, height, facing.x, facing.y, motion.Phase(c.game.clock), coat, false, motion.Clip());
        const float s = height / 72, yaw = std::atan2(facing.x, facing.y);
        const Vec side{std::cos(yaw), -std::sin(yaw)};
        for (float sign : {-1.f, 1.f})
        {
            Shape(c, Primitive::Coat, p + side * (sign * 13 * s), height * .78f, {13 * s, 19 * s, 13 * s}, Brass, yaw);
            Shape(c, Primitive::Coat, p + side * (sign * 7 * s), height * 1.03f, {4 * s, 16 * s, 4 * s}, Roof, yaw);
        }
    }
}

void GroundActor::Draw(SceneContext& c) const
{
    ScenePainter paint(c);
    const Vec base = WorldPosition();
    const bool depot = VillageAt(base + Vec{320, 420}) == 0 && !c.game.dream;
    const Color paving = depot ? Color{.75f,.81f,.88f,1} : Color{1,1,1,1};
    if (c.renderer->Model3D("street-crossing", {base.x, 0, base.y}, {40,40,40}, 0, "", 0, paving))
    {
        if (IsBossPlaza(CellAt(base))) return;
        const bool settled = VillageAt(base + Vec{320,420}) >= 0;
        const char* wild[] = {"env-plant-01-fern","env-tree-00-broadleaf",
            "env-resource-01-boulder","env-plant-03-shrub","env-tree-01-cypress"};
        for (int i = 0; i < 4; ++i)
        {
            const Vec p = base + Vec{70.f + i * 160, 590};
            const char* asset = settled ? (i == 1 ? "env-prop-04-bench" : "env-prop-05-planter")
                                        : wild[(hash >> (i*6)) % 5];
            c.renderer->Model3D(asset, {p.x,0,p.y}, {43,40,40}, settled ? 0.f : (hash >> (i*4)) % 9 * .67f);
        }
        return;
    }
    paint.Ground(
        base + Vec{320, 320}, 640, 640, c.game.dream ? Color{.13f, .10f, .19f, 1} : Color{.09f, .13f, .14f, 1}, -2);
    paint.Ground(base + Vec{320, 420}, 640, 215, {.12f, .16f, .21f, 1});
    paint.Ground(base + Vec{350, 320}, 95, 640, {.16f, .20f, .25f, 1}, .1f);
    const Color trace = c.game.dream ? Color{.53f, .38f, .76f, 1, .30f} : Color{.07f, .56f, .62f, 1, .50f};
    for (float edge : {319.f, 521.f})
    {
        paint.GroundLine(base + Vec{0, edge}, base + Vec{640, edge}, 1.2f, trace, 1);
    }
    for (int i = 0; i < 4; ++i)
    {
        const Vec center = base + Vec{70.f + i * 160, 420};
        paint.GroundLine(center - Vec{5, 0}, center + Vec{5, 0}, 2, trace, 1.3f);
        paint.GroundLine(center + Vec{0, -5}, center + Vec{0, 5}, 2, trace, 1.3f);
    }
    for (int i = 0; i < 8; ++i)
    {
        paint.GroundLine(base + Vec{i * 80.f, 315}, base + Vec{i * 80.f, 525}, .8f, {.19f, .21f, .24f, 1});
        paint.GroundLine(base + Vec{313, i * 80.f}, base + Vec{387, i * 80.f}, .8f, {.19f, .21f, .24f, 1});
    }
    for (float z : {313.f, 527.f})
    {
        paint.GroundLine(base + Vec{0, z}, base + Vec{640, z}, 3, Stone);
    }
    if (IsBossPlaza(CellAt(base))) return;
    for (int i = 0; i < 4; ++i)
    {
        const Vec p = base + Vec{70.f + i * 160, 590};
        Shape(c, Primitive::Box, p, 1, {82, 6, 43}, Stone);
        Shape(c, Primitive::Sphere, p, 12, {70, 25, 32}, {.13f, .25f, .19f, 1});
    }
}

void BuildingActor::Draw(SceneContext& c) const
{
    const Vec p = WorldPosition();
    const float w = shape.w, d = shape.d;
    const float h = homeSlot >= 0 ? std::max(shape.height, WorldPresentation::HeroHeight * 2.2f)
                                 : std::max(shape.height * 1.35f, WorldPresentation::HeroHeight * 5.5f);
    const Vec camera = c.renderCamera, player = c.renderPlayer;
    const bool occludes = World3D::SegmentHitsBox(
        {player.x, 40, player.y}, {camera.x + 220, 720, camera.y + 900}, {p.x, h * .5f, p.y}, {w, h, d});
    const int village = VillageAt(p);
    const Color tint = c.game.dream ? Color{.90f, .86f, 1, 1} :
        village == 0 ? Color{.76f,.80f,.87f,1} : Color{1,1,1,1};
    const char* villageBuildings[] = {"env-building-00-reverie-inn", "env-building-00-reverie-inn",
        "env-building-03-garden-pavilion", "env-building-02-star-market", "env-building-04-echo-theater",
        "env-building-05-dawn-warehouse", "env-building-06-mist-archive"};
    const std::string asset = homeSlot >= 0 ? "env-building-01-village-house"
        : village >= 0 ? villageBuildings[village] : "env-building-00-reverie-inn";
    c.renderer->Building3D(p.x, p.y, w, d, h, occludes ? Alpha(tint, .22f) : tint, asset,
        homeSlot >= 0 && homeSlot % 4 >= 2 ? 3.14159265f : 0.f);
    if (homeSlot >= 0)
    {
        const int village = VillageAt(p);
        const Resident* owner = nullptr;
        for (const auto& npc : c.game.residents)
        {
            if (npc.villageId == village && npc.homeSlot == homeSlot)
            {
                owner = &npc;
                break;
            }
        }
        const Vec door = HomeDoor(village, homeSlot, c.game.seed);
        const Color light = owner ? Color{.84f, .64f, .30f, 1, .25f} : Color{.20f, .27f, .31f, 1};
        Shape(c, Primitive::Box, door, 1, {28, 2, 20}, light);
    }
    const uint32_t variant = CellHash(CellAt(p), c.game.seed + static_cast<uint32_t>(w));
    const Color metal{.12f, .18f, .22f, occludes ? .22f : 1.f};
    const Color neon =
        Alpha((variant & 1) ? Color{.18f, .74f, .68f, 1, 1.35f} : Color{.98f, .31f, .14f, 1, 1.55f}, metal.a);
    // Physical equipment stays on the roof; non-colliding holograms remain above walking height.
    for (float sign : {-1.f, 1.f})
    {
        Shape(c, Primitive::Box, p + Vec{sign * w * .30f, 0}, h * .82f, {w * .15f, 18, d * .22f}, metal);
        Shape(c, Primitive::Box, p + Vec{sign * w * .30f, 0}, h * .82f + 10, {w * .16f, 2, d * .24f}, Roof);
        c.renderer->Beam3D(
            {p.x + sign * w * .45f, 20, p.y + d * .49f}, {p.x + sign * w * .45f, h * .65f, p.y + d * .49f}, 1.3f, neon);
    }
    c.renderer->Beam3D({p.x + w * .28f, h * .81f, p.y}, {p.x + w * .28f, h + 22, p.y}, 1.5f, metal);
    const Vec signPos = p + Vec{w * .26f, d * .51f};
    // A small, readable circuit glyph rather than an empty luminous rectangle.
    c.renderer->Beam3D({signPos.x, 70, signPos.y}, {signPos.x, 103, signPos.y}, 1.5f, neon);
    c.renderer->Beam3D({signPos.x - 7, 103, signPos.y}, {signPos.x + 4, 103, signPos.y}, 1.5f, neon);
    for (float y : {70.f, 86.f, 103.f})
    {
        c.renderer->Beam3D({signPos.x + 10, y, signPos.y}, {signPos.x + 20, y, signPos.y}, 1.5f, neon);
    }
    c.renderer->Beam3D({signPos.x + 20, 70, signPos.y}, {signPos.x + 20, 103, signPos.y}, 1.5f, neon);
    if (c.game.dream)
    {
        const float drift = std::sin(c.game.clock * .45f + (variant % 19)) * 5;
        for (float sign : {-1.f, 1.f})
        {
            Shape(c,
                Primitive::Box,
                p + Vec{sign * w * .16f, 0},
                h + 25 + sign * drift,
                {w * .17f, 3, d * .20f},
                {.45f, .54f, .79f, .45f, .15f},
                sign * .4f);
        }
        Shape(c, Primitive::Coat, p, h + 46 + drift, {8, 17, 8}, {.67f, .57f, .35f, .8f, .12f}, c.game.clock * .15f);
    }
}

void CacheActor::Draw(SceneContext& c) const
{
    const Vec p = WorldPosition();
    const Color body = taken ? Roof : Color{.14f, .25f, .27f, 1};
    if (c.renderer->Model3D("env-prop-01-memory-cache", {p.x,0,p.y}, {42,42,42}, 0, "",
            0, taken ? Color{.44f,.45f,.46f,1} : Color{1,1,1,1}))
        return;
    Shape(c, Primitive::Box, p, 10, {32, 20, 23}, body);
    Shape(c, Primitive::Cylinder, p, 20, {32, 12, 23}, body);
    for (float x : {-12.f, 12.f})
    {
        Shape(c, Primitive::Box, p + Vec{x, 0}, 13, {3, 24, 24}, Brass);
    }
    Shape(c, Primitive::Box, p + Vec{0, 12}, 13, {5, 7, 2}, Brass);
}

void DroneActor::Draw(SceneContext& c) const
{
    const float height = state.threat ? WorldPresentation::BossHeight * (state.threat == 2 ? 1.45f : 1.f)
                                      : WorldPresentation::MonsterHeight;
    EnemyBody(c, WorldPosition(), state, height, motion);
    if (state.threat)
    {
        const Vec p = WorldPosition();
        c.renderer->ProjectRing3D(p.x, p.y, state.threat == 2 ? 65.f : 44.f, 3, state.threat == 2 ? Violet : Brass, 1);
    }
}

void BossActor::Draw(SceneContext& c) const
{
    if (c.game.chapter.stage == LetterChapter::Stage::Twins)
    {
        for (float side : {-1.f, 1.f})
            EnemyBody(c, WorldPosition() + Vec{side * 17, 0}, state, WorldPresentation::MonsterHeight, motion);
        ScenePainter(c).GroundLine(WorldPosition() - Vec{17,0}, WorldPosition() + Vec{17,0}, 3, Violet, 34);
    }
    else EnemyBody(c, WorldPosition(), state, WorldPresentation::BossHeight, motion);
    if (state.shieldFlash > 0)
    {
        const Vec p = WorldPosition();
        c.renderer->ProjectRing3D(p.x, p.y, 52, 6, Cyan, 1);
    }
}

void PlayerActor::Draw(SceneContext& c) const
{
    ScenePainter(c).Person(c.renderPlayer,
        {.22f, .28f, .40f, 1},
        motion.Phase(c.game.clock),
        motion.attackTime > 0 ? motion.facing : c.game.player.facing,
        true,
        false,
        nullptr,
        motion.Clip());
    if (c.game.dash > 0)
    {
        ScenePainter(c).GroundLine(
            c.renderPlayer - c.game.dashDirection * 60, c.renderPlayer, 4, Alpha(Cyan, .25f), 12);
    }
    if (c.game.attack > 0)
    {
        ScenePainter(c).GroundLine(
            c.renderPlayer, c.renderPlayer + c.game.shotDirection * 28, 3, Emissive(Cyan, .25f), 28);
    }
}

void TerminalActor::Draw(SceneContext& c) const
{
    const Vec p = WorldPosition();
    if (receiver)
    {
        Shape(c, Primitive::Cylinder, p, 12, {22, 24, 22}, Roof);
        c.renderer->Beam3D({p.x, 12, p.y}, {p.x, 83, p.y}, 2.8f, Brass);
        for (int i = 0; i < 3; ++i)
        {
            const float y = 50.f + 13.f * i, span = 16.f - 4.f * i;
            c.renderer->Beam3D({p.x-span,y,p.y}, {p.x+span,y,p.y}, 2.7f, Emissive(Violet,.85f));
        }
        return;
    }
    if (c.game.chapter.enabled && Length(p - LetterChapter::Shop) < 1)
        Shape(c, Primitive::Box, p, 65, {34, 5, 6}, Emissive(Cyan,.75f));
    if (c.renderer->Model3D("postal-kiosk", {p.x,0,p.y}, {52,52,52}, 0))
        return;
    Shape(c, Primitive::Cylinder, p, 4, {40, 8, 40}, Stone);
    Shape(c, Primitive::Coat, p, 26, {28, 38, 28}, Roof);
    Shape(c, Primitive::Sphere, p, 53, {24, 24, 24}, Brass);
    Shape(c, Primitive::Sphere, p, 54, {17, 17, 17}, {.25f, .44f, .46f, 1, .12f});
}

void CitizenActor::Draw(SceneContext& c) const
{
    if (c.game.chapter.enabled)
        Shape(c, Primitive::Box, WorldPosition() + Vec{14, 1}, 32, {7, 12, 7}, Emissive(Gold,.85f));
    ScenePainter(c).Person(WorldPosition(), {.33f, .26f, .19f, 1}, motion.Phase(c.game.clock), {1, 0},
        false, false, nullptr, CharacterClip::Idle, -1);
}

void EchoActor::Draw(SceneContext& c) const
{
    ScenePainter(c).Person(WorldPosition(),
        {.42f, .37f, .64f, .65f},
        motion.Phase(c.game.clock),
        motion.speed > 1.5f || motion.attackTime > 0 ? motion.facing : state.memory.facing,
        false,
        true,
        nullptr,
        motion.Clip(),
        -2);
}

void ResidentActor::Draw(SceneContext& c) const
{
    const Color coats[] = {{.19f, .32f, .28f, 1}, {.37f, .18f, .22f, 1}, {.40f, .30f, .19f, 1}, {.31f, .25f, .42f, 1}};
    ScenePainter(c).Person(WorldPosition(),
        state.body.flash > 0 ? White : coats[static_cast<int>(state.job)],
        motion.Phase(c.game.clock + state.id * .3f),
        motion.facing,
        false,
        false,
        &c.residentSprites[static_cast<size_t>(state.job)],
        motion.Clip(),
        state.id);
}

void DropActor::Draw(SceneContext& c) const
{
    const float bob = std::sin(c.game.clock * 3 + WorldPosition().x) * 2;
    const char* models[] = {"pickup-soul","pickup-weapon","pickup-heal","pickup-magnet"};
    const Vec p = WorldPosition();
    if (c.renderer->Model3D(models[static_cast<size_t>(state.kind)], {p.x,2+bob,p.y}, {34,34,34}, .16f))
        return;
    Shape(c,
        state.kind == DropKind::Soul ? Primitive::Coat : Primitive::Box,
        WorldPosition(),
        10 + bob,
        state.kind == DropKind::Weapon ? World3D::V3{15, 5, 5} : World3D::V3{9, 12, 9},
        Emissive(DropColor(state.kind), .12f),
        c.game.clock);
}

void ProjectileActor::Draw(SceneContext& c) const
{
    const Vec p = WorldPosition() - direction * (lastTravel * (1.f - c.interpolation));
    const Vec tail = p - direction * 16;
    c.renderer->Beam3D({tail.x,28,tail.y}, {p.x,28,p.y}, 1.3f, {.91f,.64f,.25f,.8f,.65f});
    Shape(c, Primitive::Sphere, p, 28, {2.3f,2.3f,2.3f}, {1,.85f,.54f,1,.85f});
}

void RingActor::Draw(SceneContext& c) const
{
    ScenePainter(c).Ring(WorldPosition(), radius, color, width);
}

void TelegraphActor::Draw(SceneContext& c) const
{
    if (seal)
    {
        const Vec p = WorldPosition();
        const auto ink = seal == 1 ? Gold : Cyan;
        const float gap = impact ? 0.f : 1.25f - .95f * progress;
        ScenePainter painter(c);
        Vec last = p + Vec{std::cos(gap),std::sin(gap)} * radius;
        for (int i = 1; i <= 24; ++i)
        {
            const float angle = gap + (6.2831853f - 2 * gap) * i / 24;
            const Vec end = p + Vec{std::cos(angle),std::sin(angle)} * radius;
            painter.GroundLine(last, end, impact ? 5.f : 3.f, ink, 1.4f);
            last = end;
        }
        // One bar and a cross remain distinguishable when the two colors look alike.
        painter.GroundLine(p - Vec{10,0}, p + Vec{10,0}, 3, ink, 2);
        if (seal == 2) painter.GroundLine(p - Vec{0,10}, p + Vec{0,10}, 3, ink, 2);
        return;
    }
    if (c.renderer->InWorld3D())
    {
        const Vec p = WorldPosition();
        c.renderer->ProjectRing3D(p.x,p.y,radius,2,Red,progress);
        return;
    }
    Shape(c, Primitive::Cylinder, WorldPosition(), .4f, {radius * 2, .3f, radius * 2}, {.8f, .15f, .18f, .14f});
    ScenePainter(c).Ring(WorldPosition(), radius, Red, 2);
    ScenePainter(c).Ring(WorldPosition(), radius * progress, Gold, 1);
}

void SecretActor::Draw(SceneContext& c) const
{
    const Vec p = WorldPosition();
    if (mailbox && c.renderer->Model3D("env-prop-07-letter-box", {p.x, 0, p.y}, {45, 45, 45}, 0))
    {
        return;
    }
    if (!mailbox && c.renderer->Model3D("env-resource-03-dream-crystal", {p.x,12,p.y}, {27,27,27}, c.game.clock*.2f))
    {
        ScenePainter(c).Ring(p, 24, Alpha(Gold,.4f));
        return;
    }
    Shape(c, Primitive::Coat, WorldPosition(), 35, {12, 28, 12}, Brass, c.game.clock * .3f);
    ScenePainter(c).Ring(WorldPosition(), 24, Alpha(Gold, .4f));
}

void RainActor::Draw(SceneContext& c) const
{
    if (!c.game.dream)
    {
        const Vec p = WorldPosition();
        const float y = 154 - std::fmod(std::fmod(c.game.clock * 155 + p.x, 150.f) + 150.f, 150.f);
        c.renderer->Beam3D({p.x, y, p.y}, {p.x - 2, y - 11, p.y}, .6f, {.25f, .45f, .55f, .18f});
        return;
    }
    Shape(c,
        Primitive::Sphere,
        WorldPosition(),
        65 + std::sin(c.game.clock + WorldPosition().x) * 35,
        {1.8f, 1.8f, 1.8f},
        {.65f, .53f, .32f, .35f, .15f});
}

void DreamLandmarkActor::Draw(SceneContext& c) const
{
    const Vec p = WorldPosition();
    if (kind == 0)
    {
        if (!c.renderer->Model3D("env-prop-00-contract-fountain", {p.x,0,p.y}, {65,55,65}, 0))
        {
            Shape(c, Primitive::Cylinder, p, 3, {116, 6, 116}, Stone);
            Shape(c, Primitive::Cylinder, p, 9, {102, 6, 102}, Brass);
            Shape(c, Primitive::Cylinder, p, 12, {92, 2, 92}, {.19f, .36f, .43f, .85f});
            Shape(c, Primitive::Coat, p, 30, {18, 36, 18}, Stone);
            Shape(c, Primitive::Cylinder, p, 49, {55, 6, 55}, Brass);
            Shape(c, Primitive::Sphere, p, 62, {20, 24, 20}, Stone);
        }
        for (int i = 0; i < 8; ++i)
        {
            const float a = i * .785398f;
            World3D::V3 last{p.x,62,p.y};
            for (int piece = 1; piece <= 4; ++piece)
            {
                const float t = piece * .25f;
                const World3D::V3 next{p.x + std::cos(a)*40*t, 62 + 18*t - 65*t*t,
                    p.y + std::sin(a)*40*t};
                c.renderer->Beam3D(last,next,1.05f-.23f*t,{.46f,.66f,.70f,.54f});
                last = next;
            }
        }
        if (c.game.dream)
        {
            const float y = 104 + std::sin(c.game.clock * .4f) * 3;
            c.renderer->Shape3D(
                Primitive::Cylinder, {p.x, y, p.y}, {34, 2, 34}, {.15f, .18f, .30f, .75f}, 0, 1.5707963f);
            for (int i = 0; i < 12; ++i)
            {
                const float angle = i * 6.2831853f / 12;
                c.renderer->Beam3D({p.x + std::sin(angle) * 13, y + std::cos(angle) * 13, p.y + 1.2f},
                    {p.x + std::sin(angle) * 15, y + std::cos(angle) * 15, p.y + 1.2f},
                    .7f,
                    {.75f, .66f, .42f, .8f, .15f});
            }
            const float angle = c.game.clock * .08f;
            c.renderer->Beam3D(
                {p.x, y, p.y + 1.5f}, {p.x + std::sin(angle) * 11, y + std::cos(angle) * 11, p.y + 1.5f}, .9f, Gold);
            c.renderer->Beam3D({p.x, y, p.y + 1.5f},
                {p.x + std::sin(angle * .2f) * 7, y + std::cos(angle * .2f) * 7, p.y + 1.5f},
                1.2f,
                Gold);
        }
    }
    else
    {
        if (c.renderer->Model3D("env-prop-02-memory-altar", {p.x,0,p.y}, {52,60,52}, 0))
            return;
        Shape(c, Primitive::Cylinder, p, 4, {50, 8, 50}, Stone);
        Shape(c, Primitive::Coat, p, 30, {24, 48, 24}, Roof);
        Shape(c, Primitive::Sphere, p, 57, {22, 22, 22}, Brass);
        Shape(c,
            Primitive::Coat,
            p,
            83 + std::sin(c.game.clock) * 2,
            {12, 20, 12},
            {.44f, .37f, .62f, 1, .08f},
            c.game.clock * .2f);
    }
}
