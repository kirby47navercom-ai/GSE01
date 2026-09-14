/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software under the What The Hell License.
This program is distributed WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Renderer.h"
#include "Game.h"
#include "Dependencies/freeglut.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <memory>
#include <iomanip>
#include <sstream>
#include <string>
#include <windows.h>

namespace
{
    constexpr Color Ink{.035f, .052f, .082f, 1}, Cyan{.21f, .88f, .91f, 1}, Gold{1.f, .73f, .38f, 1};
    constexpr Color White{.87f, .93f, .97f, 1}, Muted{.49f, .61f, .69f, 1}, Red{.98f, .30f, .40f, 1};
    constexpr Color Green{.41f, .89f, .67f, 1}, Violet{.68f, .52f, .99f, 1};
    std::unique_ptr<Renderer> renderer;
    Sprite heroineSprite;
    bool useCharacterArt = true, showPostSettings = false;
    Game game;
    bool closing = false;
    int windowId = 0;
    HWND nativeWindow = nullptr;
    auto lastTime = std::chrono::steady_clock::now();
    double accumulator = 0;

    Color Alpha(Color c, float a)
    {
        c.a = a;
        return c;
    }

    Color Emissive(Color c, float intensity = 4.f)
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

    Point Screen(Vec world, float height = 0)
    {
        const Vec d = world - game.camera;
        return {640 + d.x + .28f * d.y, 360 + .52f * d.y - height};
    }

    void Ground(Vec center, float w, float d, Color color, float height = 0)
    {
        renderer->Quad(Screen(center + Vec{-w / 2, -d / 2}, height),
            Screen(center + Vec{w / 2, -d / 2}, height),
            Screen(center + Vec{w / 2, d / 2}, height),
            Screen(center + Vec{-w / 2, d / 2}, height),
            color);
    }

    void GroundLine(Vec a, Vec b, float width, Color color, float height = 0)
    {
        renderer->Line(Screen(a, height), Screen(b, height), width, color);
    }

    void Ring(Vec center, float radius, Color color, float width = 2)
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

    void PanelBox(float x, float y, float w, float h, Color accent)
    {
        renderer->Rect(x, y, w, h, {.025f, .038f, .062f, .95f});
        renderer->Rect(x, y, 3, h, accent);
        renderer->Rect(x + 3, y, w - 3, 1, Alpha(accent, .25f));
    }

    void Box(Obstacle b, Color neon, bool sanctuary = false)
    {
        const Vec left = b.center + Vec{-b.w / 2, b.d / 2}, right = b.center + Vec{b.w / 2, b.d / 2};
        const Vec back = b.center + Vec{b.w / 2, -b.d / 2};
        const Point p = Screen(b.center);
        if (p.x < -360 || p.x > 1580 || p.y < -160 || p.y > 1000)
        {
            return;
        }
        Ground(b.center + Vec{30, 35}, b.w + 50, b.d + 60, {0, 0, 0, .22f});
        renderer->Quad(
            Screen(right), Screen(back), Screen(back, b.height), Screen(right, b.height), {.035f, .056f, .089f, 1});
        renderer->Quad(
            Screen(left), Screen(right), Screen(right, b.height), Screen(left, b.height), {.065f, .095f, .135f, 1});
        Ground(b.center, b.w, b.d, {.105f, .15f, .195f, 1}, b.height);
        GroundLine(left, right, 3, Emissive(neon), b.height);
        GroundLine(right, back, 2, Alpha(Emissive(neon), .6f), b.height);
        for (int row = 0; row < 3; ++row)
        {
            for (int col = 0; col < 5; ++col)
            {
                const Vec at = left + Vec{18.f + col * (b.w - 36) / 5, 0};
                const Point window = Screen(at, 24.f + row * 26);
                renderer->Rect(window.x, window.y, 12, 10, Alpha(Emissive(neon), (col + row) % 3 ? .45f : .13f));
            }
        }
        Ground(b.center + Vec{0, -10}, b.w * .4f, b.d * .4f, {.05f, .075f, .105f, 1}, b.height + 4);
        const Point aerial = Screen(b.center + Vec{20, -15}, b.height + 8);
        renderer->Line(aerial, {aerial.x, aerial.y - 28}, 2, Muted);
        renderer->Ellipse(aerial.x, aerial.y - 28, 3, 3, Emissive(neon));
        if (sanctuary)
        {
            const Point door = Screen(b.center + Vec{0, b.d / 2});
            renderer->Rect(door.x - 16, door.y - 45, 32, 45, {.02f, .035f, .045f, 1});
            renderer->Rect(door.x - 13, door.y - 41, 26, 37, Alpha(Emissive(neon, game.rescued ? 6.f : 1.f), .6f));
            renderer->Text(door.x - 55, door.y - b.height + 7, L"마지막 불빛", neon, 19);
        }
    }

    void Person(Vec pos, Color color, float phase, Vec facing, bool player = false, bool inherited = false)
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
            const Color tint = inherited ? Color{.6f + color.r * .4f, .6f + color.g * .4f, .6f + color.b * .4f, .88f}
                                         : Color{1, 1, 1, 1};
            if (inherited)
            {
                Ring(pos, 24, Alpha(Emissive(color), .45f));
            }
            renderer->Image(
                heroineSprite, p.x - width / 2, p.y - height - bob, width, height, tint, facing.x < 0, .35f);
            if (player && game.invulnerable > 0)
            {
                Ring(pos, 28, Alpha(Emissive(White), .6f));
            }
            return;
        }
        renderer->Line({p.x - 7, p.y - 17}, {p.x - 9 - stride, p.y}, 6, {.065f, .085f, .13f, 1});
        renderer->Line({p.x + 7, p.y - 17}, {p.x + 9 + stride, p.y}, 6, {.065f, .085f, .13f, 1});
        renderer->Quad({p.x - 11, p.y - 43},
            {p.x + 11, p.y - 43},
            {p.x + 16, p.y - 15},
            {p.x - 16, p.y - 15},
            {.08f, .13f, .18f, 1});
        renderer->Rect(p.x - 11, p.y - 40, 5, 22, Emissive(color));
        renderer->Rect(p.x + 7, p.y - 40, 4, 22, Alpha(Emissive(color), .65f));
        renderer->Ellipse(p.x, p.y - 51, 9, 11, {.13f, .19f, .24f, 1});
        renderer->Rect(p.x - 7, p.y - 54, 14, 4, Emissive(color));
        renderer->Line(
            {p.x + 10, p.y - 34}, {p.x + 19 + facing.x * 6, p.y - 27 + facing.y * 3}, 5, {.14f, .2f, .26f, 1});
        renderer->Line({p.x + 19 + facing.x * 6, p.y - 27 + facing.y * 3},
            {p.x + 19 + facing.x * 29, p.y - 27 + facing.y * 15},
            3,
            Emissive(color));
    }

    void DrawDrone(const Enemy& e)
    {
        const Point p = Screen(e.pos);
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

    void DrawCache(Vec pos, bool taken)
    {
        const Point p = Screen(pos);
        renderer->Ellipse(p.x, p.y + 3, 22, 8, {0, 0, 0, .28f});
        renderer->Rect(p.x - 14, p.y - 19, 28, 19, taken ? Color{.075f, .10f, .13f, 1} : Color{.07f, .25f, .29f, 1});
        renderer->Rect(p.x - 15, p.y - 22, 30, 5, taken ? Muted : Emissive(Cyan));
        if (!taken)
        {
            renderer->Rect(p.x - 2, p.y - 18, 4, 12, Emissive(Cyan));
            renderer->Ellipse(p.x, p.y - 37 + std::sin(game.clock * 2) * 3, 3, 3, Emissive(Cyan));
        }
    }

    void DrawDrop(const Drop& drop)
    {
        const Point p = Screen(drop.pos);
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

    void DrawBoss()
    {
        const Point p = Screen(game.boss.pos);
        renderer->Ellipse(p.x, p.y + 3, 48, 18, {0, 0, 0, .45f});
        renderer->Quad({p.x - 34, p.y - 68},
            {p.x + 34, p.y - 68},
            {p.x + 45, p.y - 16},
            {p.x - 45, p.y - 16},
            game.boss.flash > 0 ? White : Color{.18f, .08f, .13f, 1});
        renderer->Rect(p.x - 28, p.y - 56, 56, 10, Emissive(Red));
        renderer->Line({p.x - 50, p.y - 47}, {p.x - 34, p.y - 20}, 9, Emissive(Gold));
        renderer->Line({p.x + 50, p.y - 47}, {p.x + 34, p.y - 20}, 9, Emissive(Gold));
        renderer->Text(p.x - 64, p.y - 96, L"폐기장 감시자", Red, 19);
    }

    void DrawWorld()
    {
        for (const Cell cell : game.active)
        {
            const auto& c = game.chunks.at(cell);
            Vec base{cell.first * ChunkSize, cell.second * ChunkSize};
            const float tint = (c.hash % 4) * .008f;
            Ground(base + Vec{320, 320},
                640,
                640,
                game.dream ? Color{.065f + tint, .052f, .11f + tint, 1} : Color{.045f, .075f + tint, .095f + tint, 1});
            Ground(base + Vec{320, 420}, 640, 215, {.032f, .047f, .067f, 1});
            Ground(base + Vec{350, 320}, 95, 640, {.036f, .052f, .07f, 1});
            for (int i = 0; i <= 640; i += 80)
            {
                GroundLine(base + Vec{float(i), 0}, base + Vec{float(i), 640}, 1, {.13f, .22f, .27f, .18f});
                GroundLine(base + Vec{0, float(i)}, base + Vec{640, float(i)}, 1, {.13f, .22f, .27f, .18f});
            }
            GroundLine(base + Vec{0, 303}, base + Vec{640, 303}, 3, Alpha(Emissive(game.dream ? Violet : Cyan), .5f));
            GroundLine(base + Vec{0, 535}, base + Vec{640, 535}, 2, Alpha(Cyan, .22f));
            for (int i = 0; i < 8; ++i)
            {
                Ground(base + Vec{30.f + i * 80, 422}, 32, 3, {.4f, .48f, .42f, .35f});
            }
        }
        Ring(game.player.pos, ShotRange, Alpha(Cyan, .10f), 1);
        if (game.magnetTime > 0)
        {
            Ring(game.player.pos, game.PickupRadius(), Alpha(Violet, .25f), 1);
        }
        if (const Enemy* target = game.AimTarget())
        {
            Ring(target->pos, 29, Alpha(Gold, .85f), 2);
        }
        if (game.bossAwake && game.boss.windup > 0)
        {
            const Point p = Screen(game.boss.aim);
            renderer->Ellipse(p.x, p.y, 130, 65, {.9f, .15f, .2f, .2f});
            Ring(game.boss.aim, 125, Red, 3);
            Ring(game.boss.aim, 125 * (1 - game.boss.windup / 1.1f), Gold, 2);
        }
        for (const Cell cell : game.active)
        {
            for (const auto& e : game.chunks.at(cell).enemies)
            {
                if (e.hp > 0 && e.windup > 0)
                {
                    const Point p = Screen(e.aim);
                    renderer->Ellipse(p.x, p.y, 76, 39, {.95f, .18f, .22f, .14f});
                    Ring(e.aim, 76, Red, 3);
                    Ring(e.aim, 76 * (1.f - e.windup / .65f), Alpha(Gold, .8f));
                }
            }
        }

        struct DrawItem
        {
            float depth;
            int kind;
            Cell cell;
            int index;
        };

        std::vector<DrawItem> items;
        for (const Cell cell : game.active)
        {
            auto buildings = Buildings(cell, game.seed);
            for (int i = 0; i < 2; ++i)
            {
                items.push_back({buildings[i].center.y + buildings[i].d / 2, 0, cell, i});
            }
            items.push_back({cell.second * ChunkSize + 420, 1, cell, 0});
            items.push_back({cell.second * ChunkSize + 550, 1, cell, 1});
            const auto& c = game.chunks.at(cell);
            for (size_t i = 0; i < c.drops.size(); ++i)
            {
                items.push_back({c.drops[i].pos.y, 7, cell, static_cast<int>(i)});
            }
            for (int i = 0; i < 2; ++i)
            {
                if (c.enemies[i].hp > 0)
                {
                    items.push_back({c.enemies[i].pos.y, 2, cell, i});
                }
            }
        }
        items.push_back({game.player.pos.y, 3, {}, 0});
        if (game.bossAwake && game.boss.hp > 0)
        {
            items.push_back({game.boss.pos.y, 8, {}, 0});
        }
        for (size_t i = 0; i < game.projectiles.size(); ++i)
        {
            items.push_back({game.projectiles[i].pos.y, 9, {}, static_cast<int>(i)});
        }
        items.push_back({340, 4, {}, 0});
        items.push_back({420, 5, {}, 0});
        for (size_t i = 0; i < game.echoes.size(); ++i)
        {
            if (Length(game.echoes[i].pos - game.player.pos) < 1200)
            {
                items.push_back({game.echoes[i].pos.y, 6, {}, static_cast<int>(i)});
            }
        }
        std::stable_sort(items.begin(),
            items.end(),
            [](const DrawItem& a, const DrawItem& b)
            {
                return a.depth < b.depth;
            });
        for (const auto& item : items)
        {
            const Vec base{item.cell.first * ChunkSize, item.cell.second * ChunkSize};
            switch (item.kind)
            {
            case 0:
                Box(Buildings(item.cell, game.seed)[item.index],
                    item.cell == Cell{0, 0} && item.index == 0 ? (game.rescued ? Gold : Muted)
                                                               : (game.dream ? Violet : Cyan),
                    item.cell == Cell{0, 0} && item.index == 0);
                break;
            case 1:
                DrawCache(base + (item.index ? Vec{180, 550} : Vec{430, 420}),
                    (game.chunks.at(item.cell).flags & (item.index ? 2u : 1u)) != 0);
                break;
            case 2:
                DrawDrone(game.chunks.at(item.cell).enemies[item.index]);
                break;
            case 3:
                if (game.dash > 0)
                {
                    const Point p = Screen(game.player.pos);
                    renderer->Line(
                        Screen(game.player.pos - game.dashDirection * 85), p, 18, Alpha(Emissive(Cyan), .2f));
                }
                Person(game.player.pos,
                    game.invulnerable > 0 ? White : Cyan,
                    game.player.distance * .06f,
                    game.player.facing,
                    true);
                if (game.attack > 0)
                {
                    renderer->Line(Screen(game.player.pos, 28),
                        Screen(game.player.pos + game.shotDirection * 28, 28),
                        4,
                        Emissive(Cyan));
                }
                break;
            case 4:
            {
                const Point p = Screen({550, 340});
                renderer->Ellipse(p.x, p.y + 2, 42, 16, {0, 0, 0, .3f});
                renderer->Rect(p.x - 18, p.y - 65, 36, 65, {.09f, .09f, .17f, 1});
                renderer->Rect(p.x - 14, p.y - 60, 28, 28, Emissive(Violet));
                renderer->Rect(p.x - 9, p.y - 51, 18, 3, Ink);
                renderer->Rect(p.x - 9, p.y - 43, 12, 3, Ink);
                renderer->Text(p.x - 45, p.y - 90, L"등가교환", Violet, 17);
                break;
            }
            case 5:
                Person({135, 420}, game.rescued ? Gold : Muted, 0, {1, 0});
                break;
            case 6:
            {
                const auto& e = game.echoes[item.index];
                Color color = e.role == Role::Guardian ? Green : e.role == Role::Hunter ? Red : Violet;
                if (game.secretFound)
                {
                    Ring(e.pos, 27, Emissive(Gold));
                }
                Person(e.pos, color, e.phase * 3, e.memory.facing, false, true);
                const Point p = Screen(e.pos);
                renderer->Text(p.x - 42,
                    p.y - (useCharacterArt && heroineSprite.texture ? 132.f : 82.f),
                    L"#" + std::to_wstring(e.memory.id) + L" " + RoleName(e.role),
                    color,
                    16);
                break;
            }
            case 7:
                DrawDrop(game.chunks.at(item.cell).drops[item.index]);
                break;
            case 8:
                DrawBoss();
                break;
            case 9:
            {
                const auto& p = game.projectiles[item.index];
                renderer->Line(Screen(p.pos - p.direction * 13, 28), Screen(p.pos, 28), 4, Emissive(Cyan));
                break;
            }
            }
        }
        if (game.dream && !game.secretFound)
        {
            Vec pos{575, 540};
            Point p = Screen(pos, 25);
            Ring(pos, 30, Emissive(Gold), 2);
            renderer->Text(p.x - 17, p.y - 16, L"XIII", Emissive(Gold), 22);
        }
        // Screen-space rain is cosmetic; it never drives simulation timing.
        for (int i = 0; i < 50; ++i)
        {
            float x = std::fmod(i * 151.f + game.clock * 18.f, 1280.f);
            float y = std::fmod(i * 89.f + game.clock * 210.f, 720.f);
            renderer->Line({x, y}, {x - 5, y + 17}, 1, Alpha(game.dream ? Violet : Muted, .14f));
        }
    }

    void DrawMap()
    {
        PanelBox(1050, 116, 208, 166, Muted);
        const float scale = .11f;
        const auto point = [&](Vec v) -> Point
        {
            Vec d = (v - game.player.pos) * scale;
            return {1154 + std::clamp(d.x, -92.f, 92.f), 196 + std::clamp(d.y, -61.f, 61.f)};
        };
        renderer->Line({1062, 196}, {1246, 196}, 1, Alpha(Muted, .2f));
        renderer->Line({1154, 137}, {1154, 257}, 1, Alpha(Muted, .2f));
        Point home = point({320, 380});
        renderer->Rect(home.x - 4, home.y - 4, 8, 8, Gold);
        for (const Cell cell : game.active)
        {
            for (const auto& e : game.chunks.at(cell).enemies)
            {
                if (e.hp > 0)
                {
                    Point p = point(e.pos);
                    renderer->Rect(p.x - 2, p.y - 2, 4, 4, Red);
                }
            }
        }
        for (const auto& e : game.echoes)
        {
            Point p = point(e.pos);
            renderer->Ellipse(p.x, p.y, 4, 4, Violet);
        }
        if (game.bossAwake)
        {
            const Point p = point(game.boss.pos);
            renderer->Rect(p.x - 5, p.y - 5, 10, 10, Red);
        }
        renderer->Ellipse(1154, 196, 4, 4, Cyan);
        renderer->Text(1064, 120, L"주변 지도 / N ↑", White, 16);
        renderer->Text(1064, 258, L"금색 거점 · 보라 전승", Muted, 14);
    }

    void DrawHUD()
    {
        PanelBox(22, 20, 1236, 76, Cyan);
        renderer->Text(42, 30, L"PROJECT 13", White, 26);
        renderer->Text(43, 66, L"LEVEL 1 / 잿빛 회수구역", Muted, 14);
        renderer->Text(366, 34, game.dream ? L"꿈의 층위" : L"현실의 층위", game.dream ? Violet : Cyan, 23);
        Cell cell = CellAt(game.player.pos);
        renderer->Text(560,
            37,
            L"삶 " + std::to_wstring(game.player.id) + L"   ·   구역 " + std::to_wstring(cell.first) + L", "
                + std::to_wstring(cell.second),
            White,
            20);
        renderer->Text(968,
            34,
            L"희망 " + std::to_wstring(game.hope) + L"  /  전승 " + std::to_wstring(game.echoes.size()),
            Gold,
            20);
        PanelBox(22, 115, 720, 46, Alpha(Cyan, .6f));
        renderer->Text(38, 125, game.Objective(), White, 17);
        DrawMap();

        PanelBox(22, 169, 355, 79, Cyan);
        const std::wstring experience = game.player.level == MaxLifeLevel
                                            ? L"MAX"
                                            : std::to_wstring(game.player.experience) + L" / "
                                                  + std::to_wstring(ExperienceForLevel(game.player.level));
        renderer->Text(38,
            178,
            L"Lv." + std::to_wstring(game.player.level) + L"  XP " + experience + L"   무기 +"
                + std::to_wstring(game.player.weaponRank),
            White,
            17);
        renderer->Text(38, 204, L"발사 " + Decimal(game.FireInterval()) + L"초 / 사거리 320", Muted, 16);
        renderer->Rect(38, 233, 321, 5, Ink);
        const float xpRatio = game.player.level == MaxLifeLevel
                                  ? 1.f
                                  : static_cast<float>(game.player.experience) / ExperienceForLevel(game.player.level);
        renderer->Rect(38, 233, 321 * xpRatio, 5, Cyan);
        PanelBox(22, 257, 355, 65, Violet);
        for (int i = 0; i < 4; ++i)
        {
            const auto kind = static_cast<DropKind>(i);
            renderer->Text(38 + (i % 2) * 174.f,
                266 + (i / 2) * 26.f,
                std::wstring((game.learnedDrops & (1u << i)) ? L"[완료] " : L"[수집] ") + DropName(kind),
                DropColor(kind),
                15);
        }
        if (game.bossAwake)
        {
            PanelBox(22, 331, 355, 66, Red);
            renderer->Text(38, 338, L"BOSS 폐기장 감시자  " + std::to_wstring(game.boss.hp) + L" / 360", Red, 16);
            renderer->Text(38,
                359,
                game.boss.hp <= BossMaxHp / 2 ? L"과부하 단계 / 붉은 원 밖으로 회피"
                                              : L"동쪽 구역 (1,0) / 붉은 원 밖으로 회피",
                Muted,
                14);
            renderer->Rect(38, 384, 321, 5, Ink);
            renderer->Rect(38, 384, 321.f * game.boss.hp / BossMaxHp, 5, Red);
        }

        PanelBox(22, 527, 355, 123, Cyan);
        renderer->Text(39,
            538,
            L"생명 " + std::to_wstring(game.player.hp) + L" / " + std::to_wstring(game.player.maxHp) + L"    공격 "
                + std::to_wstring(game.player.power),
            White,
            18);
        renderer->Rect(40, 569, 318, 7, {.12f, .17f, .20f, 1});
        renderer->Rect(40, 569, 318.f * game.player.hp / game.player.maxHp, 7, game.player.hp < 35 ? Red : Cyan);
        renderer->Text(39,
            587,
            L"파편 " + std::to_wstring(game.player.shards) + L"   감정: " + MoodName(game.player.mood),
            Gold,
            18);
        renderer->Text(39,
            616,
            L"명중 " + std::to_wstring(game.player.hits) + L"  회피 " + std::to_wstring(game.player.dodges) + L"  도움 "
                + std::to_wstring(game.player.helped),
            Muted,
            16);
        renderer->Text(408, 621, game.Prompt(), White, 18);
        renderer->Text(408, 552, game.autoFire ? L"자동 발사 ON (R 전환)" : L"자동 발사 OFF (SPACE 홀드)", Cyan, 16);
        renderer->Text(408,
            579,
            game.magnetTime > 0 ? L"자석 " + Decimal(game.magnetTime) + L"초 / 반경 450"
                                : L"기본 자동 습득 반경 " + std::to_wstring(static_cast<int>(game.PickupRadius())),
            Violet,
            16);
        renderer->Text(770, 579, game.dashCooldown <= 0 ? L"Q 회피 준비" : L"Q 충전 중", Cyan, 16);
        if (game.messageTime > 0)
        {
            PanelBox(22, 467, 1236, 42, Gold);
            renderer->Text(38, 477, game.message, Gold, 16);
        }
        renderer->Rect(0, 667, 1280, 53, {.016f, .025f, .043f, .97f});
        renderer->Text(
            26, 675, L"WASD 이동   R 자동 발사   SPACE 사격   Q 회피   E 보급/대화   T 꿈   TAB 기록", White, 17);
        renderer->Text(26,
            700,
            L"F5 저장   F9 불러오기   K 사망 테스트   ESC 일시정지   ·   F1 후처리 비교   F6 렌더링 설정",
            Muted,
            14);
        if (showPostSettings)
        {
            const auto& post = renderer->post;
            const auto state = [](bool enabled)
            {
                return enabled ? L"ON" : L"OFF";
            };
            PanelBox(990, 295, 268, 164, Cyan);
            renderer->Text(1006,
                304,
                renderer->PostReady() ? L"HDR → SDR / F6 닫기" : L"후처리 초기화 실패 / 직접 출력",
                White,
                15);
            renderer->Text(1006,
                330,
                std::wstring(L"F1 전체 ") + state(post.enabled) + L"   F2 블룸 " + state(post.bloom),
                Muted,
                14);
            renderer->Text(1006,
                353,
                std::wstring(L"F3 비넷 ") + state(post.vignette) + L"   F4 흐림 " + state(post.edgeBlur),
                Muted,
                14);
            renderer->Text(1006,
                376,
                L"[ / ] 노출 " + std::to_wstring(static_cast<int>(std::round(post.exposure * 100))) + L"%",
                Gold,
                15);
            renderer->Text(
                1006, 401, std::wstring(L"F7 캐릭터 ") + state(useCharacterArt) + L" / F8 초기화", Muted, 14);
            renderer->Text(1006,
                426,
                heroineSprite.texture ? L"캐릭터 1/1 로드 · UI 제외" : L"캐릭터 로드 실패 · 도형 사용",
                heroineSprite.texture ? Cyan : Red,
                14);
        }
    }

    void DrawPanel()
    {
        if (game.panel == Panel::None)
        {
            return;
        }
        renderer->Rect(0, 0, 1280, 720, {.01f, .015f, .025f, .78f});
        PanelBox(95, 110, 1090, 493, game.panel == Panel::Death ? Gold : Cyan);
        auto title = [&](const std::wstring& t)
        {
            renderer->Text(130, 140, t, White, 30);
        };
        auto line = [&](int n, const std::wstring& t, Color c = White)
        {
            renderer->Text(132, 211 + n * 40.f, t, c, 20);
        };
        switch (game.panel)
        {
        case Panel::Briefing:
            title(L"LEVEL 1 / 잿빛 회수구역");
            line(0, L"오른쪽 청록 상자를 E로 열고, 드랍에 다가가 자동 습득을 익혀봐.");
            line(1, L"사거리 320 안의 보이는 적을 자동 조준·발사해. R로 끄고 SPACE로 쏠 수도 있어.");
            line(2, L"영혼석은 경험치, 금색은 무기 강화, 초록은 회복, 보라는 자석이야.");
            line(3, L"드론 6기 처치 · 캐릭터 Lv.3 · 4종 수집 → 동쪽 보스 활성화.");
            line(4, L"보스의 붉은 예고 밖으로 Q 회피. 죽으면 이번 삶의 성장도 NPC에게 전승돼.", Gold);
            line(6, L"ENTER 시작    /    모든 안내와 선택은 게임 화면 안에서 확인할 수 있어.", Cyan);
            break;
        case Panel::Trade:
            title(L"등가교환 / 대가를 먼저 선택하세요");
            line(0, L"힘에는 몸이 필요합니다. 이 선택은 이번 삶에만 적용됩니다.");
            line(2, L"1  최대 체력 -20  →  공격력 +9  (삶당 최대 3회)", Violet);
            line(3, L"2  기억 파편 -3  →  체력 +45  (현재 상한 이내)", Green);
            line(5, L"3 또는 ESC  거래하지 않고 돌아가기", Muted);
            break;
        case Panel::Citizen:
            title(game.rescued ? L"시민 / 네가 켜준 불빛" : L"시민 / 꺼져가는 대피소");
            line(0,
                game.rescued ? L"네가 남긴 빛 덕분에 오늘도 버틸 수 있어."
                             : L"기억 파편 두 개면 이곳의 전원을 되살릴 수 있어.");
            line(2,
                game.rescued ? L"1  보급 파편 2개 건네기  →  이번 삶의 도움 기록 (삶당 1회)"
                             : L"1  파편 2개 건네기  →  희망 +2 / 관계와 전승 성향 변화",
                Gold);
            line(3, L"2  도시의 숨겨진 기록에 관해 묻기", Cyan);
            line(5, L"3 또는 ESC  돌아가기", Muted);
            break;
        case Panel::Echo:
            if (game.selectedEcho >= 0 && game.selectedEcho < static_cast<int>(game.echoes.size()))
            {
                const auto& e = game.echoes[game.selectedEcho];
                title(L"전승 #" + std::to_wstring(e.memory.id) + L" / " + RoleName(e.role));
                renderer->Text(132, 211, game.EchoDialogue(e), White, 22, 990);
                line(3,
                    L"기억: 명중 " + std::to_wstring(e.memory.hits) + L" / 회피 " + std::to_wstring(e.memory.dodges)
                        + L" / 도움 " + std::to_wstring(e.memory.helped) + L" / " + MoodName(e.memory.mood),
                    Gold);
                line(4,
                    L"남겨진 성장: Lv." + std::to_wstring(e.memory.level) + L" / 무기 +"
                        + std::to_wstring(e.memory.weaponRank) + L" / 드론 처치 " + std::to_wstring(e.memory.kills),
                    Violet);
                line(5, L"ENTER 돌아가기  /  다음 대화는 만남 횟수와 유산에 따라 달라집니다.", Muted);
            }
            break;
        case Panel::Death:
            title(L"한 삶이 끝나고, 한 생명이 태어났다");
            if (!game.echoes.empty())
            {
                const auto& e = game.echoes.back();
                line(0,
                    L"전승 #" + std::to_wstring(e.memory.id) + L"  /  " + RoleName(e.role) + L"  /  "
                        + MoodName(e.memory.mood),
                    Gold);
                line(1,
                    L"명중 " + std::to_wstring(e.memory.hits) + L"   회피 " + std::to_wstring(e.memory.dodges)
                        + L"   도움 " + std::to_wstring(e.memory.helped) + L"   이동 "
                        + std::to_wstring(static_cast<int>(e.memory.distance)) + L" 단위");
                line(2, L"사망 지점에 NPC가 남았습니다. 새 삶에서는 대피소에서 다시 시작합니다.");
                line(3, L"레벨·장비·파편은 초기화. 파밍 학습·상자·전승은 유지, 활성 보스는 회복합니다.", Muted);
                line(4,
                    L"이번 삶: Lv." + std::to_wstring(e.memory.level) + L" / 무기 +"
                        + std::to_wstring(e.memory.weaponRank) + L" / 처치 " + std::to_wstring(e.memory.kills),
                    Gold);
                line(5, L"ENTER 다음 삶 시작  /  TAB에서 전승 위치와 기억 확인", Cyan);
            }
            break;
        case Panel::Archive:
            title(L"기록보관소 / 지워지지 않은 삶");
            if (game.echoes.empty())
            {
                line(0, L"아직 전승된 삶이 없습니다. 세계는 네 선택을 기록하고 있습니다.", Muted);
            }
            for (int i = 0; i < 4; ++i)
            {
                int index = game.archivePage * 4 + i;
                if (index >= static_cast<int>(game.echoes.size()))
                {
                    break;
                }
                const auto& e = game.echoes[index];
                const Cell c = CellAt(e.pos);
                line(i,
                    L"#" + std::to_wstring(e.memory.id) + L" " + RoleName(e.role) + L" / " + MoodName(e.memory.mood)
                        + L" / 명중 " + std::to_wstring(e.memory.hits) + L" 회피 " + std::to_wstring(e.memory.dodges)
                        + L" 도움 " + std::to_wstring(e.memory.helped) + L" / 구역 " + std::to_wstring(c.first) + L","
                        + std::to_wstring(c.second),
                    Violet);
            }
            if (!game.journal.empty())
            {
                const int index = (std::max)(0, static_cast<int>(game.journal.size()) - 1 - game.journalPage);
                renderer->Text(132,
                    387,
                    L"기록 " + std::to_wstring(index + 1) + L" / " + std::to_wstring(game.journal.size()) + L"\n"
                        + game.journal[index],
                    Gold,
                    17,
                    990);
            }
            renderer->Text(132, 532, L"A / D 유산 페이지   W / S 기록 페이지   TAB 닫기   F5 저장", Muted, 18);
            break;
        case Panel::ConfirmDeath:
            title(L"테스트용 사망");
            line(0, L"이번 삶을 마치고 행동·감정을 가진 전승 NPC 한 명을 생성합니다.");
            line(2, L"ENTER 사망 확정    /    ESC 취소", Gold);
            break;
        case Panel::LevelComplete:
            title(L"LEVEL 1 완료 / 폐기장 감시자 격파");
            line(0, L"파밍, 성장, 자동 조준 사격과 회피를 익혔어.", Gold);
            line(1, L"보상: 희망 +1, 파편 +8. 보스 자리의 영혼석과 무기 강화도 회수해.");
            line(3, L"ENTER를 누르면 같은 세계에서 계속 파밍할 수 있어.");
            line(5, L"F5로 저장하면 성장·아이템·보스 격파와 전승 기록이 함께 남아.", Cyan);
            break;
        case Panel::ConfirmLoad:
            title(L"저장된 세계로 돌아가기");
            line(0, L"저장 이후의 진행을 마지막 F5 저장 상태로 되돌립니다.");
            line(2, L"ENTER 불러오기    /    ESC 취소", Gold);
            break;
        default:
            title(L"잠시 숨을 고르는 시간");
            line(0, L"시뮬레이션이 일시정지되었습니다.");
            line(2, L"ENTER 또는 ESC 계속하기  /  F5 저장  /  F9 불러오기", Cyan);
            line(4, L"창을 닫기 전에 F5로 저장하세요. 자동 저장은 하지 않습니다.", Muted);
            break;
        }
        if (game.messageTime > 0 && (game.panel == Panel::Trade || game.panel == Panel::Citizen))
        {
            renderer->Text(132, 553, game.message, Gold, 16);
        }
    }

    void Display()
    {
        if (!renderer || closing)
        {
            return;
        }
        renderer->Begin(Ink);
        DrawWorld();
        renderer->EndScene();
        DrawHUD();
        DrawPanel();
        renderer->Flush();
        glutSwapBuffers();
    }

    void Timer(int)
    {
        if (closing)
        {
            return;
        }
        if (nativeWindow && GetForegroundWindow() != nativeWindow && game.panel == Panel::None)
        {
            game.ClearInput();
            game.panel = Panel::Pause;
        }
        const auto now = std::chrono::steady_clock::now();
        accumulator += (std::min)(.1, std::chrono::duration<double>(now - lastTime).count());
        lastTime = now;
        while (accumulator >= 1.0 / 60)
        {
            game.Update(1.f / 60);
            accumulator -= 1.0 / 60;
        }
        glutPostRedisplay();
        glutTimerFunc(8, Timer, 0);
    }

    void KeyDown(unsigned char key, int, int)
    {
        if (renderer && (key == '[' || key == ']'))
        {
            renderer->post.exposure = std::clamp(renderer->post.exposure + (key == ']' ? .1f : -.1f), .25f, 3.f);
            showPostSettings = true;
            return;
        }
        game.Press(key);
    }

    void KeyUp(unsigned char key, int, int)
    {
        game.Release(key);
    }

    void Special(int key, int, int)
    {
        if (renderer)
        {
            auto& post = renderer->post;
            if (key == GLUT_KEY_F1)
            {
                post.enabled = !post.enabled;
            }
            if (key == GLUT_KEY_F2)
            {
                post.bloom = !post.bloom;
            }
            if (key == GLUT_KEY_F3)
            {
                post.vignette = !post.vignette;
            }
            if (key == GLUT_KEY_F4)
            {
                post.edgeBlur = !post.edgeBlur;
            }
            if (key == GLUT_KEY_F6)
            {
                showPostSettings = !showPostSettings;
            }
            if (key == GLUT_KEY_F7)
            {
                useCharacterArt = !useCharacterArt;
            }
            if (key == GLUT_KEY_F8)
            {
                post = PostSettings{};
                useCharacterArt = true;
            }
            if ((key >= GLUT_KEY_F1 && key <= GLUT_KEY_F4) || key == GLUT_KEY_F7 || key == GLUT_KEY_F8)
            {
                showPostSettings = true;
            }
        }
        if (key == GLUT_KEY_F5)
        {
            game.Notice(game.Save(game.savePath) ? L"세계·유산·대화 기록 저장 완료"
                                                 : L"저장 실패 / 저장 경로와 디스크 공간을 확인하세요.");
        }
        if (key == GLUT_KEY_F9)
        {
            game.panel = Panel::ConfirmLoad;
            game.ClearInput();
        }
    }

    void Resize(int w, int h)
    {
        if (renderer)
        {
            renderer->Resize(w, h);
        }
    }

    void Visibility(int state)
    {
        if (state != GLUT_VISIBLE)
        {
            game.ClearInput();
            game.panel = Panel::Pause;
        }
    }

    void Close()
    {
        closing = true;
        // Release GPU resources while the window's context still exists.
        renderer.reset();
    }
}

int main(int argc, char** argv)
{
    if (argc > 1 && std::string(argv[1]) == "--self-test")
    {
        return RunSelfTests();
    }
    const bool bloomSelfTest = argc > 1 && std::string(argv[1]) == "--bloom-self-test";
    const bool meshSelfTest = argc > 1 && std::string(argv[1]) == "--mesh-self-test";
    const auto now = static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    game = Game(static_cast<uint32_t>(now ^ (now >> 32)));
    wchar_t executable[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768)
    {
        std::cerr << "Cannot locate executable directory.\n";
        return 1;
    }
    const auto directory = std::filesystem::path(executable).parent_path();
    game.savePath = directory / L"Saves" / L"level1-v2.txt";

    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(1280, 720);
    windowId = glutCreateWindow("PROJECT 13 | Last Light | Playable Prototype");
    if (windowId <= 0)
    {
        return 1;
    }
    nativeWindow = WindowFromDC(wglGetCurrentDC());
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glewExperimental = GL_TRUE;
    const GLenum status = glewInit();
    if (status != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 required. " << glewGetErrorString(status) << "\n";
        glutDestroyWindow(windowId);
        return 1;
    }
    while (glGetError() != GL_NO_ERROR)
    {
    }
    renderer = std::make_unique<Renderer>(directory / L"Shaders");
    if (!renderer->IsInitialized())
    {
        MessageBoxW(nullptr,
            L"렌더러 초기화 실패. 실행 파일 옆 Shaders 폴더와 콘솔 로그를 확인해주세요.",
            L"PROJECT 13",
            MB_OK | MB_ICONERROR);
        renderer.reset();
        glutDestroyWindow(windowId);
        return 1;
    }
    renderer->Resize(1280, 720);
    if (bloomSelfTest || meshSelfTest)
    {
        const bool passed = meshSelfTest ? renderer->CheckMeshes() : renderer->CheckBloom();
        renderer.reset();
        glutDestroyWindow(windowId);
        return passed ? 0 : 1;
    }
    heroineSprite = renderer->LoadSprite(directory / L"Assets" / L"heroine.png");
    if (!renderer->PostReady() || !heroineSprite.texture)
    {
        showPostSettings = true;
        game.Notice(L"일부 그래픽 리소스가 준비되지 않았어. F6 상태와 콘솔 로그, Shaders / Assets 폴더를 확인해줘.");
    }
    glutIgnoreKeyRepeat(1);
    glutDisplayFunc(Display);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(Special);
    glutVisibilityFunc(Visibility);
    glutCloseFunc(Close);
    lastTime = std::chrono::steady_clock::now();
    glutTimerFunc(8, Timer, 0);
    std::wcout << L"Save: " << game.savePath.wstring()
               << L"\nF5 save / F9 load. Controls and dialogue are shown in the game.\n";
    glutMainLoop();
    renderer.reset();
    return 0;
}
