#include "stdafx.h"
#include "UIActors.h"
#include "SceneDrawing.h"
#include "WorldPresentation.h"
#include <algorithm>
#include <cmath>

using namespace SceneStyle;

namespace
{
    // Display-referred palette shared by every UI surface; no emission or post processing.
    constexpr Color Paper = UIStyle::Paper, Secondary = UIStyle::Secondary;
    constexpr Color Accent = UIStyle::Accent, Surface = UIStyle::Surface;
    constexpr Color Background = UIStyle::Background, Rule = UIStyle::Rule;
    constexpr Color Success = UIStyle::Success, Danger = UIStyle::Danger;

    void Text(
        Renderer* r, float x, float y, const std::wstring& value, int size = 20, Color color = Paper, int width = 1000)
    {
        UIStyle::Text(r, x, y, value, size, color, width);
    }

    void Card(Renderer* r, float x, float y, float w, float h)
    {
        constexpr float cut = 10;
        r->Quad({x + cut, y}, {x + w, y}, {x + w, y + h - cut}, {x + cut, y + h - cut}, Surface);
        r->Quad({x + cut, y}, {x + cut, y + h - cut}, {x, y + h - cut}, {x, y + cut}, Surface);
        r->Quad({x, y + h - cut}, {x + w, y + h - cut}, {x + w - cut, y + h}, {x, y + h}, Surface);
        r->Line({x + cut, y}, {x + w, y}, 1, Rule);
        r->Line({x, y + cut}, {x + cut, y}, 1, Accent);
        r->Line({x + w, y + h - cut}, {x + w - cut, y + h}, 1, Accent);
        r->Line({x, y + h}, {x + w - cut, y + h}, 1, Rule);
    }

    void Fade(Renderer* r, float x, float y, float w, float h, float alpha = .85f)
    {
        // Shared quad instances, not new meshes or oversized raster panel assets.
        for (int i = 0; i < 12; ++i)
        {
            const float falloff = std::clamp((1.f - i / 12.f) * 2.f, 0.f, 1.f);
            r->Rect(x + w * i / 12, y, w / 12 + 1, h, Alpha(Background, alpha * falloff));
        }
    }

    void Seal(Renderer* r, float x, float y, float size, Color color = Accent)
    {
        r->Line({x, y - size}, {x, y + size}, 1, color);
        r->Line({x - size, y}, {x + size, y}, 1, color);
        r->Line({x, y - size * .65f}, {x + size * .4f, y}, 1, color);
        r->Line({x + size * .4f, y}, {x, y + size * .65f}, 1, color);
        r->Line({x, y + size * .65f}, {x - size * .4f, y}, 1, color);
        r->Line({x - size * .4f, y}, {x, y - size * .65f}, 1, color);
    }

    void Key(Renderer* r, float x, float y, const std::wstring& key, float width = 36)
    {
        r->Rect(x, y, width, 28, Alpha(Surface, .9f));
        r->Line({x, y}, {x + width, y}, 1, Rule);
        r->Line({x, y + 28}, {x + width, y + 28}, 1, Rule);
        Text(r, x + 8, y + 3, key, 16, Paper, static_cast<int>(width - 12));
    }

    void Command(Renderer* r,
        float x,
        float y,
        const std::wstring& key,
        const std::wstring& label,
        bool primary = false,
        float width = 304,
        bool enabled = true)
    {
        Fade(r, x, y, width, 52, primary && enabled ? .85f : .4f);
        const Color ink = enabled ? Paper : Secondary;
        r->Line({x, y + 52}, {x + width, y + 52}, 1, primary && enabled ? Accent : Rule);
        if (primary && enabled)
        {
            r->Line({x, y + 18}, {x + 6, y + 26}, 2, Accent);
            r->Line({x + 6, y + 26}, {x, y + 34}, 2, Accent);
        }
        Text(r, x + 18, y + 15, key, 17, enabled ? Accent : Secondary, 76);
        Text(r, x + 111, y + 12, label, 21, ink, static_cast<int>(width - 122));
    }

    void Meter(Renderer* r, float x, float y, float width, float ratio, Color color, float height = 5)
    {
        UIStyle::Meter(r, x, y, width, ratio, color, height);
    }

    void Portrait(Renderer* r, const Sprite& art, float center, float bottom, float height, float alpha = 1)
    {
        if (!art.texture || art.height <= 0)
        {
            return;
        }
        const float width = height * art.width / art.height;
        r->Image(art, center - width / 2, bottom - height, width, height, {1, 1, 1, alpha});
    }

    void Sheet(Renderer* r, const std::wstring&, const std::wstring& title, const std::wstring& subtitle)
    {
        r->Rect(0, 0, 1280, 720, Background);
        Fade(r, 0, 0, 640, 720, .6f);
        r->Ellipse(1178, 81, 42, 42, Alpha(Accent, .16f));
        r->Ellipse(1194, 66, 40, 40, Background);
        Seal(r, 64, 42, 12);
        r->Line({86, 42}, {190, 42}, 1, Rule);
        Text(r, 64, 78, title, 38);
        Text(r, 66, 137, subtitle, 19, Secondary, 1140);
        r->Line({64, 184}, {1216, 184}, 1, Rule);
        r->Line({64, 184}, {176, 184}, 2, Accent);
        r->Line({64, 640}, {1216, 640}, 1, Rule);
    }

    void Fact(Renderer* r, float x, float y, const std::wstring& label, const std::wstring& value)
    {
        Text(r, x, y, label, 16, Secondary, 230);
        Text(r, x, y + 31, value, 29, Paper, 250);
    }

    std::wstring Short(const std::wstring& value, size_t limit)
    {
        return value.size() > limit ? value.substr(0, limit - 1) + L"…" : value;
    }

    void Circle(Renderer* r, float x, float y, float radius, Color color)
    {
        for (int i = 0; i < 32; ++i)
        {
            const float a = i * 6.2831853f / 32, b = (i + 1) * 6.2831853f / 32;
            r->Line({x + std::cos(a) * radius, y + std::sin(a) * radius},
                {x + std::cos(b) * radius, y + std::sin(b) * radius},
                1,
                color);
        }
    }

    void Action(Renderer* r, float x, const wchar_t* key, const wchar_t* label, float ready, int symbol)
    {
        const Color icon = ready >= 1 ? Paper : Alpha(Paper, .3f);
        r->Ellipse(x, 625, 25, 25, Surface);
        Circle(r, x, 625, 25, ready >= 1 ? Accent : Rule);
        if (symbol == 0)
        {
            r->Line({x + 5, 613}, {x - 6, 627}, 2, icon);
            r->Line({x - 6, 627}, {x + 5, 623}, 2, icon);
            r->Line({x + 5, 623}, {x - 4, 638}, 2, icon);
        }
        else if (symbol == 1)
        {
            Circle(r, x, 625, 9, Paper);
            r->Line({x - 13, 625}, {x + 13, 625}, 1, Paper);
            r->Line({x, 612}, {x, 638}, 1, Paper);
        }
        else
        {
            r->Ellipse(x, 625, 11, 11, Paper);
            r->Ellipse(x + 5, 621, 10, 10, Surface);
        }
        Key(r, x - 17, 661, key, 34);
        Text(r, x - 32, 575, label, 17, Secondary, 82);
        if (ready < 1)
        {
            Meter(r, x - 22, 653, 44, ready, Accent, 2);
        }
    }
}

void WorldLabelsActor::Draw(SceneContext& context) const
{
    const auto& g = context.game;
    if (g.panel != Panel::None || g.showSociety)
    {
        return;
    }
    auto* r = context.renderer;
    ScenePainter paint(context);
    std::array<WorldPresentation::Rect, 64> occupied{};
    size_t occupiedCount = 0;
    for (const auto& box :
        {WorldPresentation::Rect{24, 28, 425, 226}, {24, 543, 433, 153}, {965, 525, 283, 173}, {1085, 20, 160, 190}})
    {
        occupied[occupiedCount++] = box;
    }
    if (g.bossAwake)
    {
        occupied[occupiedCount++] = {477, 26, 540, 75};
    }
    if (context.showDebugStats)
    {
        occupied[occupiedCount++] = {32, 276, 360, 251};
    }
    if (context.showPostSettings)
    {
        occupied[occupiedCount++] = {875, 229, 373, 264};
    }
    const auto onscreen = [](Point p)
    {
        return p.x > 12 && p.x < 1268 && p.y > 12 && p.y < 708;
    };
    const auto label = [&](Vec pos, float height, const std::wstring& name, const std::wstring& detail)
    {
        const Point p = paint.Screen(pos, height);
        if (onscreen(p))
        {
            WorldPresentation::Rect box{};
            if (WorldPresentation::PlaceLabel({p.x, p.y}, 220, 58, occupied, occupiedCount, box))
            {
                const Point placed{box.x + 110, box.y + 58};
                if (std::abs(placed.y - p.y) > 8)
                {
                    r->Line(placed, p, 1, Rule);
                }
                UIStyle::Nameplate(r, placed, name, detail);
            }
        }
    };
    const auto health = [&](Vec pos, float height, int hp, int maxHp, bool hostile)
    {
        const Point p = paint.Screen(pos, height);
        if (onscreen(p) && maxHp > 0)
        {
            WorldPresentation::Rect box{};
            if (WorldPresentation::PlaceLabel({p.x, p.y + 8}, 58, 8, occupied, occupiedCount, box))
            {
                UIStyle::Meter(r, box.x, box.y, 58, static_cast<float>(hp) / maxHp, hostile ? Danger : Success, 4);
            }
        }
    };
    const auto* nearest = g.NearestResident(130);
    const Drop* nearestDrop = nullptr;
    float dropDistance = 65;
    for (const auto& npc : g.residents)
    {
        if (npc.body.hp <= 0)
        {
            continue;
        }
        const bool hostile =
            npc.hostility > 0 || (npc.job == Vocation::Raider && npc.raidWeight >= .6f && !g.InTown(g.player.pos));
        if (nearest && nearest->id == npc.id)
        {
            label(npc.body.pos,
                WorldPresentation::ResidentHeight + 25,
                npc.name,
                std::wstring(JobName(npc.job)) + (hostile ? L" · 적대" : L" · I 대화"));
        }
        if (npc.body.hp < npc.maxHp || hostile)
        {
            health(npc.body.pos, WorldPresentation::ResidentHeight + 10, npc.body.hp, npc.maxHp, hostile);
        }
    }
    const Resident* nearbyHome = nullptr;
    float homeDistance = 95;
    for (const auto& npc : g.residents)
    {
        const float distance = Length(npc.home - g.player.pos);
        if (distance < homeDistance)
        {
            nearbyHome = &npc;
            homeDistance = distance;
        }
    }
    if (nearbyHome)
    {
        label(nearbyHome->home, 30, nearbyHome->name + L"의 집",
            std::wstring(Villages()[nearbyHome->villageId].name) + L" · "
                + std::to_wstring(nearbyHome->homeSlot + 1) + L"번지");
    }
    for (const Cell cell : g.active)
    {
        const auto& chunk = g.chunks.at(cell);
        for (const auto& enemy : chunk.enemies)
        {
            if (enemy.hp > 0 && (enemy.hp < 60 || enemy.windup > 0))
            {
                health(enemy.pos, WorldPresentation::MonsterHeight + 10, enemy.hp, 60, true);
            }
        }
        for (int i = 0; i < 2; ++i)
        {
            const Vec pos{cell.first * ChunkSize + (i ? 180 : 430), cell.second * ChunkSize + (i ? 550 : 420)};
            if (!(chunk.flags & (i ? 2u : 1u)) && Length(pos - g.player.pos) < 85 && g.ClearPath(pos, g.player.pos))
            {
                label(pos, 42, L"기억 보급함", L"E 열기");
            }
        }
        for (const auto& drop : chunk.drops)
        {
            const float distance = Length(drop.pos - g.player.pos);
            if (distance < dropDistance)
            {
                nearestDrop = &drop;
                dropDistance = distance;
            }
        }
    }
    if (nearestDrop)
    {
        label(nearestDrop->pos, 30, DropName(nearestDrop->kind), L"다가가면 습득");
    }
    if (Length(g.player.pos - Vec{135, 420}) < 130)
    {
        label({135, 420}, WorldPresentation::ResidentHeight + 25, StoryCitizenName, L"E 대화");
    }
    if (Length(g.player.pos - Vec{550, 340}) < 100)
    {
        label({550, 340}, 103, L"등가교환", L"E 계약");
    }
    for (const auto& echo : g.echoes)
    {
        if (Length(echo.pos - g.player.pos) < 100)
        {
            label(echo.pos,
                WorldPresentation::HeroHeight + 25,
                L"전승자 " + std::to_wstring(echo.memory.id),
                std::wstring(RoleName(echo.role)) + L" · E 대화");
        }
    }
    for (const auto& village : Villages())
    {
        const Vec pos{village.cell.first * ChunkSize + 350, village.cell.second * ChunkSize + 570};
        if (Length(pos - g.player.pos) < 120)
        {
            label(pos,
                148,
                village.name,
                village.id == 0 && g.dreamEvidence == 7 && !g.dreamEnding ? L"Z / X 계약 선택" : L"꿈의 분수");
        }
    }
    const Vec shrines[] = {{840, 420}, {-240, 420}, {350, 1060}};
    for (int i = 0; i < 3; ++i)
    {
        if (Length(shrines[i] - g.player.pos) < 95)
        {
            label(shrines[i], 130, L"기억 " + std::to_wstring(i + 1), L"G 조사");
        }
    }
    if (g.bossAwake && g.boss.hp > 0)
    {
        label(g.boss.pos, WorldPresentation::BossHeight + 25, L"꿈의 문지기", L"보스");
    }
}

void DebugStatsActor::Draw(SceneContext& context) const
{
    if (!context.showDebugStats)
    {
        return;
    }
    auto* r = context.renderer;
    Card(r, 32, 276, 360, 251);
    Text(r, 54, 289, L"성능", 18, Accent);
    Text(r, 316, 289, L"F10", 17, Secondary, 50);
    float y = 328;
    for (const auto& line : context.debugLines)
    {
        Text(r, 54, y, line, 17, Paper, 318);
        y += 26;
    }
}

void MinimapActor::Draw(SceneContext& context) const
{
    const auto& game = context.game;
    if (game.panel != Panel::None || game.showSociety)
    {
        return;
    }
    auto* r = context.renderer;
    // Existing actor origin is (0,-96).
    constexpr float cx = 1158, cy = 211, radius = 68;
    r->Ellipse(cx, cy, radius, radius, Surface);
    Circle(r, cx, cy, radius + 3, Rule);
    r->Line({cx - 52, cy}, {cx + 52, cy}, 1, Alpha(Secondary, .16f));
    r->Line({cx, cy - 52}, {cx, cy + 52}, 1, Alpha(Secondary, .16f));
    const auto marker = [&](Vec pos, Color color, float size)
    {
        const Vec d = (pos - game.player.pos) * .10f;
        if (Length(d) < radius - size - 5)
        {
            r->Ellipse(cx + d.x, cy + d.y, size, size, color);
        }
    };
    for (const auto& village : Villages())
    {
        marker({village.cell.first * ChunkSize + 320, village.cell.second * ChunkSize + 420}, Gold, 4);
    }
    for (const auto cell : game.active)
    {
        for (const auto& e : game.chunks.at(cell).enemies)
        {
            if (e.hp > 0)
            {
                marker(e.pos, Danger, 2.5f);
            }
        }
    }
    for (const auto& npc : game.residents)
    {
        if (npc.body.hp > 0)
        {
            marker(npc.body.pos, npc.hostility > 0 ? Danger : Secondary, 2);
        }
    }
    if (game.chapter.enabled)
    {
        const Vec delta = (game.ChapterDestination() - game.player.pos) * .10f;
        const Vec offset = Length(delta) > 57 ? Unit(delta) * 57 : delta;
        Seal(r, cx + offset.x, cy + offset.y, 5);
        if (game.chapter.stage == LetterChapter::Stage::Route)
        {
            marker(LetterChapter::Night, Violet, 5);
        }
        if (!game.echoes.empty())
        {
            marker(game.echoes.back().pos, Violet, 3);
        }
    }
    else
    {
        for (const auto& echo : game.echoes)
        {
            marker(echo.pos, Violet, 3);
        }
    }
    for (Vec p : {Vec{840, 420}, Vec{-240, 420}, Vec{350, 1060}})
    {
        marker(p, Gold, 3);
    }
    if (game.bossAwake)
    {
        marker(game.boss.pos, Danger, 5);
    }
    r->Quad({cx, cy - 6}, {cx + 4, cy + 4}, {cx, cy + 2}, {cx - 4, cy + 4}, Paper);
    Text(r, cx - 5, cy - 97, L"N", 16, Paper, 22);
    const int village = VillageAt(game.player.pos);
    Text(r,
        cx - 45,
        cy + 82,
        game.dream     ? L"꿈의 이면"
        : village >= 0 ? Villages()[village].name
                       : L"꿈의 외곽",
        17,
        Paper,
        150);
}

void HUDActor::Draw(SceneContext& context) const
{
    const auto& g = context.game;
    if (g.panel != Panel::None || g.showSociety)
    {
        return;
    }
    auto* r = context.renderer;
    // Combat HUD has three anchors: objective, vitality, and actions. No dashboard cards.
    Fade(r, 24, 28, 418, 135);
    Seal(r, 43, 47, 9);
    Text(r, 65, 34, g.chapter.enabled ? L"01 · 배달되지 않은 편지" : L"끝나지 않는 새벽", 17, Accent, 340);
    const std::wstring objective = g.chapter.enabled     ? g.ChapterObjective()
                                   : g.levelOneComplete  ? g.Objective()
                                   : g.bossAwake         ? L"꿈의 문지기"
                                   : g.learnedDrops == 0 ? L"보급 상자 조사"
                                                         : L"꿈의 외곽 탐색";
    Text(r, 43, 65, Short(objective, 24), 23, Paper, 344);
    Text(r,
        43,
        122,
        g.chapter.enabled ? std::wstring(L"룬  ") + LetterChapter::RuneName(g.chapter.rune)
                                + (g.chapter.runeReady ? L"  ·  발동 준비" : L"")
        : g.levelOneComplete ? L"TAB  기록"
                             : L"사냥 " + std::to_wstring(std::min(6, g.farmKills)) + L" / 6   ·   성장 "
                                   + std::to_wstring(g.player.level) + L" / 3",
        17,
        Secondary,
        350);
    if (!g.chapter.enabled && g.learnedDrops == 0 && !g.levelOneComplete)
    {
        Key(r, 361, 116, L"E", 32);
    }

    Fade(r, 24, 575, 433, 121, .92f);
    Seal(r, 53, 619, 20);
    if (g.chapter.enabled && g.chapter.hiddenMail)
    {
        Seal(r, 53, 619, 11, Gold);
    }
    Text(r, 89, 583, L"계승자", 23, Paper, 170);
    Text(r, 290, 589, L"Lv." + std::to_wstring(g.player.level), 18, Accent, 88);
    const Color vitality = g.player.hp < g.player.maxHp * .35f ? Danger : Success;
    Meter(r, 89, 623, 272, static_cast<float>(g.player.hp) / g.player.maxHp, vitality, 7);
    const float xp = g.player.level == MaxLifeLevel
                         ? 1.f
                         : static_cast<float>(g.player.experience) / ExperienceForLevel(g.player.level);
    Meter(r, 89, 639, 272, xp, Accent, 2);
    Text(r, 89, 655, std::to_wstring(g.player.hp) + L" / " + std::to_wstring(g.player.maxHp), 17, Paper, 140);
    Text(r, 263, 655, L"무기 +" + std::to_wstring(g.player.weaponRank), 17, Secondary, 115);
    Text(r, 42, 543, L"파편 " + std::to_wstring(g.player.shards), 18, Paper, 250);

    Action(r, 1014, L"Q", L"회피", 1.f - std::clamp(g.dashCooldown / 1.1f, 0.f, 1.f), 0);
    Action(r, 1100, L"R", g.autoFire ? L"자동" : L"수동", 1, 1);
    Action(r, 1186, g.chapter.enabled ? L"TAB" : L"T", g.chapter.enabled ? L"기록" : L"꿈 전환", 1, 2);
    if (g.dashCooldown > 0)
    {
        Text(r, 1008, 617, std::to_wstring(static_cast<int>(std::ceil(g.dashCooldown))), 19, Paper, 35);
    }
    Text(r, 1035, 525, g.pkMode ? L"PK 활성" : L"ESC 메뉴", 17, g.pkMode ? Danger : Secondary, 192);
    if (g.bossAwake && g.boss.hp > 0)
    {
        // Ends before the minimap; no overlapping boss/status panels.
        Fade(r, 477, 26, 540, 75);
        Seal(r, 497, 51, 9);
        Text(r,
            520,
            34,
            g.chapter.enabled ? (g.chapter.recovery > 0 ? L"우편 문지기 · 반격 기회" : L"우편 문지기 · 방어 중")
                              : L"꿈의 문지기",
            22,
            Paper,
            400);
        Meter(r, 497, 76, 472, static_cast<float>(g.boss.hp) / BossMaxHp, Danger, 5);
    }
    if (g.messageTime > 0)
    {
        const float opacity = std::clamp(g.messageTime, 0.f, 1.f);
        Fade(r, 24, 172, 425, 82, opacity * .9f);
        r->Line({43, 181}, {43, 231}, 1, Alpha(Accent, opacity));
        Text(r, 57, 180, Short(g.message, 40), 18, Alpha(Paper, opacity), 336);
    }
    const auto chapterPrompt = g.chapter.enabled ? g.ChapterPrompt() : std::wstring{};
    const auto* npc = chapterPrompt.empty() ? g.NearestResident(100) : nullptr;
    const std::wstring prompt = npc ? npc->name + L" · 대화" : !chapterPrompt.empty() ? chapterPrompt : g.Prompt();
    if (npc || prompt.rfind(L"E ", 0) == 0)
    {
        Fade(r, 452, 648, 445, 46, .95f);
        Key(r, 464, 657, npc ? L"I" : L"E", 32);
        Text(r, 510, 659, Short(npc ? prompt : prompt.substr(2), 22), 18, Paper, 340);
    }

    if (context.showPostSettings)
    {
        Card(r, 875, 229, 373, 264);
        Text(r, 896, 244, L"화면 설정", 24);
        Text(r, 1180, 249, L"F6", 17, Secondary, 50);
        const auto state = [](bool value)
        {
            return value ? L"켜짐" : L"꺼짐";
        };
        Text(r, 896, 293, std::wstring(L"F1 후처리  ") + state(r->post.enabled), 18, Paper, 330);
        Text(r,
            896,
            326,
            std::wstring(L"F2 블룸  ") + state(r->post.bloom) + L"   F3 비넷  " + state(r->post.vignette),
            17,
            Secondary,
            330);
        Text(r, 896, 359, std::wstring(L"F4 가장자리 흐림  ") + state(r->post.edgeBlur), 18, Paper, 330);
        Text(r, 896, 392, L"[ / ] 노출  " + Decimal(r->post.exposure), 18, Paper, 330);
        Text(r, 896, 438, L"3D 월드 렌더링   ·   F8 기본값", 17, Secondary, 330);
    }
}

void PanelActor::Draw(SceneContext& context) const
{
    auto& g = context.game;
    auto* r = context.renderer;
    if (g.panel == Panel::None)
    {
        return;
    }
    if (g.panel == Panel::Briefing)
    {
        r->Rect(0, 0, 1280, 720, Background);
        r->Ellipse(996, 320, 212, 212, Alpha(Accent, .12f));
        r->Ellipse(1084, 263, 196, 196, Background);
        Circle(r, 996, 320, 225, Rule);
        r->Line({996, 50}, {996, 95}, 1, Accent);
        r->Line({996, 545}, {996, 675}, 1, Rule);
        Seal(r, 996, 58, 12);
        Portrait(r, context.heroineSprite, 996, 675, 552);
        Fade(r, 0, 0, 740, 720, .65f);
        Seal(r, 77, 75, 15);
        Text(r, 112, 61, L"첫 번째 꿈 · 몽유 마을", 19, Accent, 590);
        Text(r, 70, 155, g.chapter.enabled ? L"배달되지\n않은 편지" : L"끝나지 않는\n새벽", 64, Paper, 636);
        Text(r, 76, 340, L"죽음은 기억을 남긴다.", 25, Secondary, 560);
        r->Line({76, 409}, {474, 409}, 1, Rule);
        Command(r, 76, 461, L"ENTER", L"여행 시작", true, 370);
        Text(r,
            76,
            550,
            g.chapter.enabled ? L"서쪽의 오르페에게 말을 걸어 편지를 받으세요."
                              : L"보급 상자를 조사해 첫 여정을 준비하세요.",
            20,
            Paper,
            590);
        Text(r, 76, 589, L"WASD 이동    E 조사    Q 회피", 18, Secondary, 590);
        Text(r, 76, 661, L"삶  " + std::to_wstring(g.player.id), 18, Accent, 340);
        return;
    }

    if (g.panel == Panel::Citizen || g.panel == Panel::Echo)
    {
        const bool citizen = g.panel == Panel::Citizen;
        r->Rect(0, 0, 1280, 720, {0, 0, 0, .22f});
        // Cinematic lower wash replaces the floating document/card dialogue.
        for (int i = 0; i < 12; ++i)
        {
            r->Rect(0, 350.f + i * 31.f, 1280, 31, Alpha(Background, .25f + i * .06f));
        }
        Portrait(r, citizen ? context.residentSprites[3] : context.heroineSprite, 210, 720, 470);
        Fade(r, 403, 398, 877, 178, .9f);
        Seal(r, 432, 418, 10);
        std::wstring speaker = citizen ? std::wstring(StoryCitizenName) : L"남겨진 기억";
        std::wstring dialogue = g.rescued ? L"네가 남긴 빛 덕분에 오늘도 버틸 수 있어."
                                          : L"기억 파편 두 개면, 이곳의 불을 다시 켤 수 있어.";
        if (!citizen && g.selectedEcho >= 0 && g.selectedEcho < static_cast<int>(g.echoes.size()))
        {
            const auto& echo = g.echoes[g.selectedEcho];
            speaker = L"전승자 " + std::to_wstring(echo.memory.id) + L" · " + RoleName(echo.role);
            dialogue = g.EchoDialogue(echo);
        }
        Text(r, 456, 402, speaker, 24, Accent, 716);
        Text(r, 430, 452, dialogue, 22, Paper, 742);
        if (citizen)
        {
            Command(r, 430, 584, L"1", L"파편 2개 건네기", true, 348, g.player.shards >= 2 && !g.player.helped);
            Command(r, 799, 584, L"2", L"숨겨진 기록", false, 348);
        }
        else
        {
            Command(r, 430, 584, L"ENTER", L"기억을 간직한다", true, 410);
        }
        Text(r, 432, 663, citizen ? L"3 / ESC  대화 종료" : L"ESC  대화 종료", 18, Secondary, 580);
        if (g.messageTime > 0 && citizen)
        {
            Fade(r, 430, 303, 792, 70, .9f);
            Text(r, 445, 312, Short(g.message, 58), 18, Paper, 727);
        }
        return;
    }

    switch (g.panel)
    {
    case Panel::Letter:
    case Panel::LetterShop:
    case Panel::LetterSignal:
    {
        const bool letter = g.panel == Panel::Letter, shop = g.panel == Panel::LetterShop;
        Sheet(r,
            L"POST / 01",
            letter ? L"반송된 편지"
            : shop ? L"동쪽 우편 상점"
                   : L"야간 우편 신호",
            letter ? L"전달자 오르페 · 목적지 안개 서고" : L"경로는 이번 여정 동안 유지돼요.");
        Card(r, 64, 222, 770, 285);
        const std::wstring detail =
            letter ? g.ChapterLetter()
            : shop
                ? L"3파편 · 체력 회복과 갈래탄.\n대시 뒤 첫 사격이 세 갈래로 퍼져요.\n낮 우편로에는 꿈짐승이 더 많아요."
                : L"무료 · 잔향탄. 대시 뒤 첫 사격이 더 멀리 닿아요.\n야간 신호를 따르면 두 매복 지점을 피할 수 있어요.\n세 번째 신호 곁에 아직 비워지지 않은 우편함이 있어요.";
        Text(r, 92, 254, detail, 24, Paper, 700);
        Command(r,
            92,
            420,
            L"1",
            letter ? L"편지와 수당 받기"
            : shop ? L"구매하고 출발"
                   : L"신호에 응답",
            true,
            420,
            !shop || g.player.shards >= 3);
        Text(r, 66, 660, L"1 / ENTER  선택 확정   ·   ESC  돌아가기", 18, Secondary);
        break;
    }
    case Panel::Trade:
        Sheet(r, L"EXCHANGE", L"등가교환", L"이번 삶에 적용되는 계약");
        Card(r, 64, 222, 548, 318);
        Seal(r, 118, 262, 14);
        Text(r, 154, 248, L"힘의 계약", 27);
        Fact(r, 92, 310, L"획득", L"공격력 +9");
        Fact(r, 356, 310, L"대가", L"최대 체력 −20");
        Text(r, 92, 404, L"교환 " + std::to_wstring(g.player.trades) + L"/3 · 삶마다 최대 세 번", 18, Secondary, 450);
        Command(
            r, 92, 465, L"1", g.player.trades < 3 ? L"계약 체결" : L"교환 한도 도달", true, 488, g.player.trades < 3);
        Card(r, 636, 222, 580, 318);
        r->Ellipse(690, 268, 13, 13, Accent);
        r->Ellipse(697, 263, 12, 12, Surface);
        Text(r, 724, 248, L"회복의 계약", 27);
        Fact(r, 664, 310, L"획득", L"체력 +45");
        Fact(r, 950, 310, L"대가", L"파편 3개");
        Text(r,
            664,
            404,
            L"보유 파편 " + std::to_wstring(g.player.shards) + L" · 최대 체력을 넘지 않아요",
            18,
            Secondary,
            510);
        Command(r, 664, 465, L"2", L"회복 교환", true, 524, g.player.shards >= 3 && g.player.hp < g.player.maxHp);
        if (g.messageTime > 0)
        {
            Text(r, 66, 572, Short(g.message, 65), 19, Danger, 1120);
        }
        Text(r, 66, 662, L"3 / ESC   교환하지 않고 돌아가기", 18, Secondary);
        break;

    case Panel::Archive:
    {
        Sheet(r, L"ARCHIVE", L"남겨진 기억", L"전승과 선택의 기록");
        Text(r, 66, 210, L"전승된 삶", 21);
        for (int i = 0; i < 4; ++i)
        {
            const int index = g.archivePage * 4 + i;
            if (index >= static_cast<int>(g.echoes.size()))
            {
                break;
            }
            const auto& e = g.echoes[index];
            const Cell cell = CellAt(g.chapter.enabled ? e.memory.pos : e.pos);
            const float y = 250 + i * 82.f;
            Card(r, 64, y, 466, 70);
            Text(r,
                82,
                y + 10,
                (g.chapter.enabled ? std::to_wstring(i + 1) + L" · " : L"") + L"#" + std::to_wstring(e.memory.id)
                    + L"  " + RoleName(e.role),
                21,
                Paper,
                430);
            Text(r,
                82,
                y + 41,
                L"Lv." + std::to_wstring(e.memory.level) + L"   " + MoodName(e.memory.mood) + L"   구역 "
                    + std::to_wstring(cell.first) + L"," + std::to_wstring(cell.second),
                17,
                Secondary,
                430);
        }
        if (g.echoes.empty())
        {
            Text(r, 84, 280, L"아직 남겨진 삶이 없어요.", 21, Secondary, 425);
        }
        Card(r, 558, 211, 658, 388);
        const bool book =
            g.chapter.enabled && g.selectedEcho >= 0 && g.selectedEcho < static_cast<int>(g.echoes.size());
        Text(r, 584, 235, book ? L"사망의 책" : L"사건 기록", 24);
        if (book)
        {
            const auto& e = g.echoes[g.selectedEcho];
            const Cell cell = CellAt(e.memory.pos);
            Fact(r, 584, 282, L"사인", LetterChapter::CauseName(e.cause));
            Fact(r,
                584,
                355,
                L"선택 / 룬",
                std::wstring(LetterChapter::RouteName(e.route)) + L" / " + LetterChapter::RuneName(e.rune));
            Text(r,
                584,
                435,
                L"사망 구역 " + std::to_wstring(cell.first) + L"," + std::to_wstring(cell.second),
                20,
                Paper,
                560);
            Text(r,
                584,
                485,
                g.chapter.hiddenMail ? L"금빛 우편 인장 · 해금됨"
                                     : L"이전 계승자의 기록을 들고 세 번째 신호를 찾아보세요.",
                18,
                Secondary,
                560);
        }
        else if (!g.journal.empty())
        {
            const int index = std::max(0, static_cast<int>(g.journal.size()) - 1 - g.journalPage);
            Text(r, 584, 287, g.journal[index], 22, Paper, 606);
            Text(r, 584, 553, std::to_wstring(index + 1) + L" / " + std::to_wstring(g.journal.size()), 18, Secondary);
        }
        else
        {
            Text(r, 584, 295, L"앞으로의 선택이 이곳에 남습니다.", 21, Secondary, 596);
        }
        Text(r,
            66,
            662,
            g.chapter.enabled ? L"1–4 책 읽기   ·   A / D 페이지   ·   W / S 사건   ·   TAB 닫기"
                              : L"A / D 전승 페이지    W / S 사건 기록    TAB 닫기",
            18,
            Secondary);
        break;
    }
    case Panel::Death:
    case Panel::LevelComplete:
    {
        const bool death = g.panel == Panel::Death;
        if (g.chapter.enabled)
        {
            Sheet(r,
                death ? L"LAST POST" : L"DELIVERED",
                death ? L"사망의 책" : L"배달 완료",
                death ? L"당신의 마지막 순간이 한 권의 책으로 남았어요."
                      : L"지워진 이름들이 서고의 장부에 다시 돌아왔어요.");
            Portrait(r, context.heroineSprite, 1040, 623, 404, .85f);
            if (death && !g.echoes.empty())
            {
                const auto& e = g.echoes.back();
                const Cell cell = CellAt(e.memory.pos);
                Fact(r, 66, 232, L"마지막 피해", LetterChapter::CauseName(e.cause));
                Fact(r,
                    66,
                    320,
                    L"경로 / 룬",
                    std::wstring(LetterChapter::RouteName(e.route)) + L" / " + LetterChapter::RuneName(e.rune));
                Text(r,
                    66,
                    412,
                    L"구역 " + std::to_wstring(cell.first) + L"," + std::to_wstring(cell.second)
                        + L" · 이번 여정의 장비와 파편은 남지 않아요.",
                    21,
                    Secondary,
                    700);
            }
            else
            {
                Text(r,
                    66,
                    270,
                    L"편지의 발신인은 문지기였어요.\n그는 사람을 막는 대신, 그들의 이름을 지키고 있었어요.",
                    24,
                    Paper,
                    700);
            }
            Command(r, 66, 566, L"ENTER", L"새 여정 준비", true, 370);
            Text(r, 66, 662, L"F5 저장 · 본편에서 TAB으로 기록 열기", 18, Secondary);
            break;
        }
        Sheet(r,
            death ? L"INHERITANCE" : L"COMPLETE",
            death ? L"전승" : L"꿈의 문지기 격파",
            death ? L"당신의 마지막 순간을 기억하는 생명이 태어났다." : L"첫 번째 관문을 통과했다.");
        Portrait(r, context.heroineSprite, 1040, 623, 404, .85f);
        if (death && !g.echoes.empty())
        {
            const auto& e = g.echoes.back();
            Fact(r, 66, 230, L"전승", L"#" + std::to_wstring(e.memory.id) + L" " + RoleName(e.role));
            Fact(r, 354, 230, L"마지막 감정", MoodName(e.memory.mood));
            Fact(r, 66, 350, L"남겨진 성장", L"Lv." + std::to_wstring(e.memory.level));
            Fact(r, 354, 350, L"전투 기록", std::to_wstring(e.memory.kills) + L" 처치");
            Text(r,
                66,
                480,
                L"새 삶은 마을에서 시작해요. 장비·파편은 초기화되지만\n전승, 상자와 파밍 학습은 세계에 남습니다.",
                21,
                Secondary,
                700);
        }
        else
        {
            Fact(r, 66, 240, L"희망", L"+1");
            Fact(r, 354, 240, L"기억 파편", L"+8");
            Text(r,
                66,
                383,
                L"보스가 남긴 영혼석과 무기 강화를 회수하세요.\n같은 세계에서 탐험과 사냥을 계속할 수 있어요.",
                23,
                Paper,
                720);
        }
        Command(r, 66, 568, L"ENTER", death ? L"다음 삶 시작" : L"탐험 계속하기", true, 370);
        Text(r, 66, 662, L"TAB 전승 기록    ·    F5 저장", 18, Secondary);
        break;
    }
    case Panel::ConfirmDeath:
    case Panel::ConfirmLoad:
    {
        const bool load = g.panel == Panel::ConfirmLoad;
        Sheet(r,
            L"CONFIRM",
            load ? L"저장된 세계로 돌아갈까요?" : L"이번 삶을 마칠까요?",
            load ? L"저장 이후의 진행은 마지막 저장 상태로 돌아갑니다."
                 : L"테스트용 사망입니다. 현재 행동·감정을 가진 NPC가 생성됩니다.");
        Text(r,
            66,
            267,
            load ? L"현재 진행을 보존하려면 먼저 취소하세요."
                 : L"장비·레벨·파편은 초기화되며 이 선택은 되돌릴 수 없어요.",
            24,
            Paper,
            1080);
        Command(r, 66, 445, L"ENTER", load ? L"불러오기" : L"사망 확정", true, 350);
        Command(r, 440, 445, L"ESC", L"취소", false, 300);
        break;
    }
    case Panel::Pause:
    {
        Sheet(r, L"PAUSE", L"여행의 기록", L"일시정지");
        Command(r, 64, 226, L"ENTER", L"계속하기", true, 376);
        Command(r, 64, 294, L"F5", L"진행 저장", false, 376);
        Command(r, 64, 362, L"F9", L"불러오기", false, 376);
        Command(r, 64, 430, L"TAB", L"기록보관소", false, 376);
        Text(r,
            66,
            504,
            L"공격 " + std::to_wstring(g.player.power) + L" · 발사 " + Decimal(g.FireInterval()) + L"초",
            18,
            Paper,
            365);
        Card(r, 480, 226, 736, 374);
        Text(r, 508, 246, L"조작 안내", 24);
        const wchar_t* controls[] = {L"WASD   이동       SPACE   사격       Q   회피",
            L"E   보급·상호작용       R   자동 사격       T   꿈 전환",
            L"I   주민 대화       B / V   구매·판매       P   PK",
            L"N   주민 현황       G   기억 조사       K   사망 테스트",
            L"F6   화면 설정       F10   성능       F11   배칭 비교"};
        for (int i = 0; i < 5; ++i)
        {
            Text(r, 508, 294 + i * 37.f, controls[i], 18, Secondary, 680);
        }
        Text(r, 508, 501, L"성장 · 드랍 수집", 20);
        for (int i = 0; i < 4; ++i)
        {
            const bool collected = (g.learnedDrops & (1u << i)) != 0;
            Text(r,
                508 + i * 166.f,
                540,
                std::wstring(collected ? L"✓ " : L"− ") + DropName(static_cast<DropKind>(i)),
                17,
                collected ? Success : Secondary,
                163);
        }
        Text(r,
            66,
            538,
            L"파편 " + std::to_wstring(g.player.shards) + L" · 꿈결 " + std::to_wstring(g.cargo),
            18,
            Paper,
            398);
        Text(r, 66, 588, L"자동 저장 없음 · F5 저장", 18, Secondary, 365);
        Text(r, 66, 662, L"ESC 계속하기", 18, Secondary);
        break;
    }
    default:
        break;
    }
}

void SocietyHUDActor::Draw(SceneContext& context) const
{
    const auto& g = context.game;
    if (g.panel != Panel::None || !g.showSociety)
    {
        return;
    }
    auto* r = context.renderer;
    Sheet(r, L"SOCIETY", L"주민 수첩", L"가장 가까운 마을 · 실시간 갱신");
    const float columns[] = {80, 310, 530, 680, 810, 925, 1060};
    const float widths[] = {220, 210, 135, 110, 100, 115, 135};
    const wchar_t* labels[] = {L"주민", L"현재 목표", L"체력", L"자산", L"꿈결", L"깨달음", L"약탈 성향"};
    for (int c = 0; c < 7; ++c)
    {
        Text(r, columns[c], 201, labels[c], 17, Secondary, 170);
    }
    int village = VillageAt(g.player.pos);
    if (village < 0)
    {
        float nearest = 1.e9f;
        for (const auto& town : Villages())
        {
            const float distance =
                Length(g.player.pos - Vec{town.cell.first * ChunkSize + 320, town.cell.second * ChunkSize + 420});
            if (distance < nearest)
            {
                nearest = distance;
                village = town.id;
            }
        }
    }
    std::vector<const Resident*> population;
    for (const auto& npc : g.residents)
    {
        if (npc.villageId == village)
        {
            population.push_back(&npc);
        }
    }
    constexpr int pageSize = 12;
    const int pages = (std::max)(1, (static_cast<int>(population.size()) + pageSize - 1) / pageSize);
    const int page = (std::min)(g.societyPage, pages - 1);
    Text(r, 940, 151, std::wstring(Villages()[village].name) + L" · " + std::to_wstring(population.size()) + L"명",
        18, Accent, 250);
    Text(r, 66, 170, L"[ / ] 페이지 " + std::to_wstring(page + 1) + L" / " + std::to_wstring(pages)
                        + L" · 이름 옆 숫자는 자택 주소", 16, Secondary, 800);
    for (int i = 0; i < pageSize && page * pageSize + i < static_cast<int>(population.size()); ++i)
    {
        const auto& npc = *population[page * pageSize + i];
        const float y = 238 + i * 29.f;
        if (i % 2 == 0)
        {
            r->Rect(64, y - 2, 1152, 29, {.075f, .09f, .12f, 1});
        }
        const Color ink = npc.body.hp > 0 ? Paper : Secondary;
        const std::wstring values[] = {npc.name + L" · " + std::to_wstring(npc.homeSlot + 1),
            IntentName(npc.intent),
            std::to_wstring(npc.body.hp) + L" / " + std::to_wstring(npc.maxHp),
            std::to_wstring(npc.wealth),
            std::to_wstring(npc.goods),
            std::to_wstring(npc.insight),
            std::to_wstring(static_cast<int>(npc.raidWeight * 100)) + L"%"};
        for (int c = 0; c < 7; ++c)
        {
            Text(r, columns[c], y, values[c], 18, ink, widths[c]);
        }
    }
    Text(r,
        66,
        602,
        g.dreamEnding          ? L"꿈의 결말이 확정되었어요. 세계의 삶은 계속됩니다."
        : g.dreamEvidence == 7 ? L"분수 (350,570)에서 Z 꿈 유지 / X 떠날 권리 개방"
                               : L"기억 제단   동 (840,420)   서 (−240,420)   남 (350,1060) · G 조사",
        18,
        Accent,
        1140);
    Text(r, 66, 662, L"N 닫기    I 대화    P PK    B 구매    V 판매", 18, Secondary, 700);
    Text(r, 820, 662, g.pkMode ? L"PK 활성화" : L"PK 비활성화", 18, g.pkMode ? Danger : Success, 350);
}
