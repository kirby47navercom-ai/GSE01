#include "stdafx.h"
#include "UIActors.h"
#include "GameAudio.h"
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
        r->Rect(x, y, w, h, Surface);
        r->Rect(x, y, w, 3, Rule);
        r->Rect(x, y, 28, 3, Success);
        r->Line({x, y + h}, {x + w, y + h}, 1, Rule);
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

    void HudPlate(Renderer* renderer, const Sprite& plate, float x, float y, float width, float height)
    {
        if (plate.texture)
            renderer->Image(plate, x, y, width, height);
        else
            Fade(renderer, x, y, width, height);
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
        r->Rect(x, y + 2, width, 26, Rule);
        r->Rect(x, y, width, 25, Background);
        r->Rect(x, y, 2, 25, Success);
        Text(r, x + 5, y - 1, key, r->ViewportWidth() <= 800 ? (key.size() > 2 && width < 50 ? 19 : 24) : 16, Paper, static_cast<int>(width - 7));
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
        const Color ink = enabled ? Paper : Secondary;
        const Color edge = enabled && primary ? Accent : Rule;
        r->Rect(x, y, width, 52, Alpha(Surface, enabled ? .96f : .60f));
        r->Rect(x, y, enabled && primary ? 4.f : 1.f, 52, edge);
        r->Line({x, y + 52}, {x + width, y + 52}, 1, edge);
        Key(r, x + 14, y + 12, key, 76);
        Text(r, x + 104, y + 10, label, r->ViewportWidth() <= 800 ? 26 : 21, ink, static_cast<int>(width - 114));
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

    void Sheet(Renderer* r, const Sprite& backdrop, const std::wstring& title, const std::wstring& subtitle)
    {
        r->Rect(0, 0, 1280, 720, Background);
        if (backdrop.texture)
            r->Image(backdrop, 0, 0, 1280, 720);
        r->Rect(0, 0, 1280, 720, Alpha(Background, .64f));
        r->Rect(0, 637, 1280, 83, Surface);
        r->Rect(46, 84, 3, 71, Accent);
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

    void Action(Renderer* r, const Sprite& icon, float x, const wchar_t* key, const std::wstring& label, float ready, Color state)
    {
        constexpr float y = 636, width = 112;
        r->Rect(x, y, width, 57, Surface);
        if (icon.texture)
            Portrait(r, icon, x + 26, y + 28, 21, ready < 1 ? .55f : 1.f);
        Key(r, x + 5, y + 27, key, 43);
        Text(r, x + 50, y + 19, label, r->ViewportWidth() <= 800 && label.size() <= 2 ? 22 : 16, Paper, 62);
        r->Rect(x, y + 55, width, 2, Rule);
        if (ready > 0)
            r->Rect(x, y + 55, width * ready, 2, state);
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
    const bool comparing = g.chapter.enabled && g.chapter.stage == LetterChapter::Stage::Route;
    for (const auto& box :
        {WorldPresentation::Rect{17, 21, comparing ? 625.f : 455.f, g.messageTime > 0 ? (comparing ? 385.f : 330.f) : (comparing ? 228.f : 180.f)}, {5, 583, 394, 124}, {904, 605, 351, 90}, {429, 593, 468, 109}, {1085, 20, 160, 190}})
    {
        occupied[occupiedCount++] = box;
    }
    if (g.bossAwake)
    {
        occupied[occupiedCount++] = {469, 15, 581, 94};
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
    const int localVillage = VillageAt(g.player.pos);
    if (localVillage >= 0)
    {
        const Vec vault = VillageCenter(localVillage) + Vec{30,0};
        if (Length(vault - g.player.pos) < 110)
            label(vault, 46, L"중앙 금고", std::to_wstring(g.councils[localVillage].vault) + L" 파편");
    }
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
            if (enemy.hp > 0 && (enemy.hp < enemy.FieldHealth() || enemy.windup > 0 || enemy.threat))
            {
                const float height = enemy.threat ? WorldPresentation::BossHeight * (enemy.threat == 2 ? 1.45f : 1.f)
                                                  : WorldPresentation::MonsterHeight;
                health(enemy.pos, height + 10, enemy.hp, enemy.FieldHealth(), true);
                if (enemy.threat)
                    label(enemy.pos, height + 38, enemy.threat == 2 ? L"마왕" : L"필드 보스",
                        enemy.threat == 2 ? L"주민 연합 격퇴 대상" : L"동부 사냥터");
            }
        }
        for (int i = 0; i < 2; ++i)
        {
            const Vec pos{cell.first * ChunkSize + (i ? 180 : 430), cell.second * ChunkSize + (i ? 550 : 420)};
            if (!(chunk.flags & (i ? 2u : 1u)) && Length(pos - g.player.pos) < 85 && g.ClearPath(pos, g.player.pos))
            {
                label(pos, 42, L"기억 보급함", g.chapter.enabled && cell == Cell{0, LetterChapter::SupplyRow} && i == 1 ? L"회복 보급" : L"보급");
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
    if (g.chapter.enabled && g.chapter.stage == LetterChapter::Stage::Letter &&
        Length(g.player.pos - LetterChapter::Sender) < 130)
        label(LetterChapter::Sender, WorldPresentation::ResidentHeight + 25, L"오르페", L"편지 발신인");
    if (!g.chapter.enabled && Length(g.player.pos - Vec{135, 420}) < 130)
    {
        label({135, 420}, WorldPresentation::ResidentHeight + 25, StoryCitizenName, L"시민");
    }
    if (!g.chapter.enabled && Length(g.player.pos - Vec{550, 340}) < 100)
    {
        label({550, 340}, 103, L"등가교환", L"교환 단말");
    }
    for (const auto& echo : g.echoes)
    {
        if (Length(echo.pos - g.player.pos) < 100)
        {
            label(echo.pos,
                WorldPresentation::HeroHeight + 25,
                L"전승자 " + std::to_wstring(echo.memory.id),
                std::wstring(RoleName(echo.role)) + L" · 전승 기록");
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
    for (int i = 0; !g.chapter.enabled && i < 3; ++i)
    {
        if (Length(shrines[i] - g.player.pos) < 95)
        {
            label(shrines[i], 130, L"기억 " + std::to_wstring(i + 1), L"G 조사");
        }
    }
    if (g.bossAwake && g.boss.hp > 0)
    {
        label(g.boss.pos, WorldPresentation::BossHeight + 25, g.chapter.stage == LetterChapter::Stage::Twins ? L"쌍둥이자리" : g.chapter.enabled ? L"우편 문지기" : L"꿈의 문지기",
            g.boss.shieldFlash > 0 ? L"방어 · 피해 차단" : L"보스");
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
    if (context.radar.texture)
        r->Image(context.radar, cx - 75, cy - 75, 150, 150);
    else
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
    if (!game.chapter.enabled)
    {
        for (Vec p : {Vec{840, 420}, Vec{-240, 420}, Vec{350, 1060}})
            marker(p, Gold, 3);
    }
    if (game.bossAwake)
    {
        marker(game.boss.pos, Danger, 5);
    }
    if (game.chapter.enabled ? game.chapter.stage != LetterChapter::Stage::Complete : game.bossAwake)
    {
        if (game.chapter.enabled && game.chapter.stage == LetterChapter::Stage::Road && !game.chapter.hiddenMail &&
            (game.chapter.heardSignals < 3 || game.chapter.postboxClue))
        {
            const Vec goal = game.chapter.heardSignals < 3 ? LetterChapter::Relays[game.chapter.heardSignals] : LetterChapter::Postbox;
            const Vec delta = (goal - game.player.pos) * .10f;
            const Vec offset = Length(delta) > 46 ? Unit(delta) * 46 : delta;
            Circle(r, cx + offset.x, cy + offset.y, 5, Violet);
        }
        const auto destination = [&](Vec position, Color color)
        {
            const Vec delta = (position - game.player.pos) * .10f;
            if (Length(delta) <= radius - 10)
            {
                Seal(r, cx + delta.x, cy + delta.y, 6, color);
                return;
            }
            const Vec dir = Unit(delta);
            const Vec side{-dir.y, dir.x};
            const Vec base = Vec{cx, cy} + dir * (radius - 9);
            const Vec tip = base + dir * 7;
            const Vec left = base + side * 4, right = base - side * 4;
            r->Line({left.x, left.y}, {tip.x, tip.y}, 2, color);
            r->Line({tip.x, tip.y}, {right.x, right.y}, 2, color);
        };
        if (game.chapter.enabled)
        {
            const auto goals = game.ChapterDestinations();
            destination(goals.primary, Accent);
            if (goals.alternate) destination(*goals.alternate, Violet);
        }
        else destination(game.boss.pos, Danger);
    }
    if (game.deathWaypoint)
    {
        const Vec delta = (*game.deathWaypoint - game.player.pos) * .10f;
        const Vec offset = Length(delta) > radius - 9 ? Unit(delta) * (radius - 9) : delta;
        const Point at{cx + offset.x, cy + offset.y};
        r->Line({at.x-4, at.y-4}, {at.x+4, at.y+4}, 2, Danger);
        r->Line({at.x-4, at.y+4}, {at.x+4, at.y-4}, 2, Danger);
    }
    const Vec heading = Unit(game.dash > 0 ? game.dashDirection : game.player.facing);
    const auto arrowPoint = [&](float forward, float sideways) -> Point
    {
        return {cx + heading.x * forward - heading.y * sideways,
            cy + heading.y * forward + heading.x * sideways};
    };
    r->Ellipse(cx, cy, 9, 9, Background);
    r->Quad(arrowPoint(8, 0), arrowPoint(-5, 5), arrowPoint(-2, 0), arrowPoint(-5, -5), Paper);
    Text(r, cx - 5, cy - 97, L"N", 16, Paper, 22);
    const int village = VillageAt(game.player.pos);
    r->Rect(cx - 75, cy + 77, 150, 31, Surface);
    r->Rect(cx - 75, cy + 77, 3, 31, Accent);
    Text(r,
        cx - 62,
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
    const bool compact = r->ViewportWidth() <= 800;
    const bool route = g.chapter.enabled && g.chapter.stage == LetterChapter::Stage::Route;
    const bool replies = g.chapter.stage == LetterChapter::Stage::Replies;
    const bool road = g.chapter.enabled && g.chapter.stage == LetterChapter::Stage::Road;
    const bool showRune = g.chapter.enabled && g.chapter.rune != LetterChapter::Rune::None;
    const float h = (route || replies) ? 218.f : road ? 179.f : showRune || !g.chapter.enabled ? 139.f : 105.f;
    HudPlate(r, context.nightMailPanel, 18, 21, (route || replies) ? 620.f : 451.f, h);
    Seal(r, 43, 47, 9);
    Text(r, 65, 34, g.chapter.stage >= LetterChapter::Stage::Replies ? L"02 · 수신인이 두 명인 편지" : g.chapter.enabled ? L"01 · 배달되지 않은 편지" : L"끝나지 않는 새벽", 17, Accent, 340);
    const std::wstring objective = g.chapter.enabled     ? g.ChapterObjective()
                                   : g.levelOneComplete  ? g.Objective()
                                   : g.bossAwake         ? g.Objective()
                                   : g.learnedDrops == 0 ? L"보급 상자 조사"
                                                         : L"꿈의 외곽 탐색";
    Text(r, 43, 62, objective, compact ? 26 : 22, Paper, 394);
    if (route)
    {
        Text(r, 43, 99, L"동쪽 상점 · 3파편 / 완전 회복 / 추가 매복", compact ? 24 : 20, Accent, 571);
        Text(r, 43, 129, L"갈래탄 · Q 뒤 첫 발에 보조 탄 2발", compact ? 22 : 18, Paper, 571);
        Text(r, 43, 166, L"북쪽 신호 · 무료 / 회복 없음 / 두 매복 우회", compact ? 24 : 20, Violet, 571);
        Text(r, 43, 196, L"잔향탄 · Q 뒤 첫 발의 사거리 증가", compact ? 22 : 18, Paper, 571);
    }
    if (replies)
    {
        Text(r, 43, 102, g.ReplyPostmarks(), compact ? 23 : 20, Accent, 566);
        Text(r, 43, 140, L"02:40 보급권 · 체력 최대 +30", compact ? 22 : 18, Paper, 566);
        Text(r, 43, 173, g.chapter.hiddenMail ? std::wstring(L"03:10 금빛 소인 · ") + Villages()[g.ReplyVillage()].name
            : L"03:10 마지막 발신지 · 주소 증언", compact ? 22 : 18, Paper, 566);
    }
    if (road)
    {
        std::wstring side;
        if (!g.bossAwake && CellAt(g.player.pos).first == 0 && std::abs(CellAt(g.player.pos).second - LetterChapter::PatrolRow) <= 1)
            side = L"순찰 구간 · Q 회피 또는 옆길";
        else if (std::abs(g.player.pos.y - LetterChapter::SupplyCache.y) < 930)
        {
            const auto cache = g.chunks.find({0, LetterChapter::SupplyRow});
            if (cache != g.chunks.end() && !(cache->second.flags & 2u))
                side = L"서쪽 보급함 · 회복 +30";
        }
        if (!g.chapter.hiddenMail && side.empty())
            side = g.chapter.heardSignals == 3
                ? (g.chapter.postboxClue ? L"녹슨 우편함 E 조사" : L"유리새벽 주민에게 I로 소문 듣기")
                : L"보라색 중계기 추적";
        if (!side.empty())
            Text(r, 43, 153, (g.chapter.hiddenMail ? L"" : L"선택 " + std::to_wstring(g.chapter.heardSignals) + L"/3 · ")
                + side, compact ? 22 : 18, Success, 393);
    }
    if (!replies && (showRune || !g.chapter.enabled))
    {
        Text(r,
            43,
            119,
            g.chapter.enabled ? std::wstring(L"룬  ") + LetterChapter::RuneName(g.chapter.rune)
                                    + (g.chapter.preciseRune ? L" · 정밀 강화" : g.chapter.runeReady ? L"  ·  발동 준비" : L"")
            : g.levelOneComplete ? L"TAB  기록"
                                 : L"사냥 " + std::to_wstring(std::min(6, g.farmKills)) + L" / 6   ·   성장 "
                                       + std::to_wstring(g.player.level) + L" / 3",
            17,
            Secondary,
            350);
    }

    if (context.vitals.texture)
        r->Image(context.vitals, 5, 569, 394, 144);
    else
        HudPlate(r, context.nightMailPanel, 18, 580, 374, 124);
    const bool wounded = g.player.hp < g.player.maxHp * .35f;
    const Color vitality = wounded ? Danger : Success;
    Seal(r, 44, 609, 10, g.chapter.enabled && g.chapter.hiddenMail ? Gold : Accent);
    Text(r, 63, 595, L"계승자  Lv." + std::to_wstring(g.player.level), 18, Paper, 167);
    Text(r, 224, 595, std::to_wstring(g.player.hp) + L" / " + std::to_wstring(g.player.maxHp), compact ? 26 : 19, vitality, 128);
    Meter(r, 42, 627, 303, static_cast<float>(g.player.hp) / g.player.maxHp, vitality, 8);
    const float xp = g.player.level == MaxLifeLevel
                         ? 1.f
                         : static_cast<float>(g.player.experience) / ExperienceForLevel(g.player.level);
    Meter(r, 42, 640, 303, xp, Accent, 2);
    Text(r, 48, 649, L"파편 " + std::to_wstring(g.player.shards), compact ? 22 : 17, Paper, 150);
    Text(r, 224, 649, L"무기 +" + std::to_wstring(g.player.weaponRank), compact ? 22 : 17, Paper, 125);

    const float dashReady = 1.f - std::clamp(g.dashCooldown / 1.1f, 0.f, 1.f);
    Action(r, context.evade, 906, L"Q", dashReady < 1 ? std::to_wstring(static_cast<int>(std::ceil(g.dashCooldown))) + L"초" : L"회피", dashReady, Success);
    Action(r, context.reticle, 1024, L"R", g.autoFire ? L"자동" : L"수동", 1, g.autoFire ? Success : Rule);
    Action(r, g.chapter.enabled ? context.logbook : context.signal, 1142, g.chapter.enabled ? L"TAB" : L"T", g.chapter.enabled ? L"기록" : L"꿈 전환", 1, Accent);
    Text(r, 1142, 608, g.pkMode ? L"PK 활성" : L"ESC 메뉴", 16, g.pkMode ? Danger : Secondary, 112);
    if (g.bossAwake && g.boss.hp > 0)
    {
        // Ends before the minimap; no overlapping boss/status panels.
        if (context.threat.texture)
            r->Image(context.threat, 469, 15, 581, 94);
        else
            Fade(r, 477, 26, 540, 75);
        Text(r,
            600,
            41,
            g.chapter.stage == LetterChapter::Stage::Twins ? (g.chapter.recovery > 0 ? L"쌍둥이자리 · 반격 기회" : g.chapter.stampStep == 1 ? L"첫 소인 · 벗어나기" : g.chapter.stampStep == 2 ? L"둘째 소인 · 다시 이동" : L"쌍둥이자리 · 두 소인") : g.chapter.enabled ? (g.chapter.recovery > 0 ? L"우편 문지기 · 반격 기회" : L"우편 문지기 · 방어 중")
                              : L"꿈의 문지기",
            22,
            Paper,
            400);
        Meter(r, 586, 76, 348, static_cast<float>(g.boss.hp) / BossMaxHp, Danger, 5);
    }
    if (g.messageTime > 0)
    {
        const float top = 24 + h;
        const float opacity = std::clamp(g.messageTime, 0.f, 1.f);
        if (context.radio.texture)
            r->Image(context.radio, 17, top, 455, 144, {1, 1, 1, opacity});
        else
            Fade(r, 24, top + 18, 440, 112, opacity * .9f);
        std::wstring toast = g.message;
        if (toast.size() > 64)
        {
            const auto end = toast.find_last_of(L" .!?", 49);
            if (end != std::wstring::npos)
                toast = toast.substr(0, end) + L"…  TAB 기록";
        }
        Text(r, 43, top + 32, toast, compact ? 21 : 18, Alpha(Paper, opacity), 350);
    }
    const auto prompt = g.Prompt();
    const bool interact = prompt.rfind(L"E ", 0) == 0;
    const auto* npc = g.NearestResident(130);
    if (interact || npc)
    {
        const bool both = interact && npc;
        const float y = both ? 593.f : 644.f;
        HudPlate(r, context.nightMailPanel, 429, y, 468, both ? 109.f : 56.f);
        if (interact)
        {
            Key(r, 448, y + 13, L"E", 46);
            Text(r, 510, y + 10, prompt.substr(3), compact ? 26 : 20, Paper, 350);
        }
        if (npc)
        {
            const float line = both ? y + 60 : y + 10;
            Key(r, 448, line + 3, L"I", 46);
            Text(r, 510, line, npc->name + L" · 대화", compact ? 26 : 20, Paper, 350);
        }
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
        Text(r, 896, 425, std::wstring(L"F7 화면 흔들림  ") + state(context.screenShake), 18, Paper, 330);
        Text(r, 896, 458, L"3D 월드 렌더링   ·   F8 기본값", 17, Secondary, 330);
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
        if (context.arrival.texture)
            r->Image(context.arrival, 0, 0, 1280, 720);
        else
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
        Text(r, 76, 589, L"WASD 이동 · E 조사 · Q 회피\nSPACE 사격 · R 자동/수동 전환", 22, Paper, 590);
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
        if (context.radio.texture)
            r->Image(context.radio, 389, 351, 866, 223);
        else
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
        Text(r, 430, 452, dialogue, 22, Paper, 625);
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
            context.console,
            letter ? L"반송된 편지"
            : shop ? L"동쪽 우편 상점"
                   : L"야간 우편 신호",
            letter ? L"전달자 오르페 · 목적지 안개 서고" : L"경로는 이번 여정 동안 유지돼요.");
        Card(r, 64, 222, 770, 285);
        const Sprite& exhibit = letter ? context.envelope : shop ? context.postalShop : context.signal;
        Portrait(r, exhibit, 1032, 540, shop ? 330.f : letter ? 218.f : 286.f);
        const std::wstring detail =
            letter ? g.ChapterLetter()
            : shop
                ? L"3파편 · 체력 완전 회복 · 추가 매복\n갈래탄은 Q 회피 뒤 첫 사격에 보조 탄 두 발이 붙어요.\n상점 장부에 편지를 맡긴 사람의 서명이 남아 있어요."
                : L"무료 · 회복 없음 · 두 매복 우회\n잔향탄은 Q 회피 뒤 첫 사격의 사거리가 늘어나요.";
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
        if (shop && g.player.shards < 3)
            Text(r, 92, 520, L"파편 부족 · 북쪽 야간 우편은 무료예요.", 22, Danger, 700);
        Text(r, 66, 660, L"1 / ENTER  선택 확정   ·   ESC  돌아가기", 18, Secondary);
        break;
    }
    case Panel::Ledger:
        Sheet(r, context.archive, L"수신인 정정 장부", L"기록을 대조하고 두 이름을 연결하세요.");
        Text(r, 70, 230, g.ReplyPostmarks(), 24, Accent, 1080);
        Text(r, 70, 290, L"빈집 사망 기록 · 형, 02:55.    회수한 우편 · 03:10, 두 번째 필체.", 22, Paper, 1100);
        Command(r, 70, 370, L"1", L"사망 기록은 형 · 마지막 발신은 동생", true, 900);
        Command(r, 70, 448, L"2", L"사망 기록은 동생 · 마지막 발신은 형", false, 900);
        if (g.message.find(L"기각:") == 0) Text(r, 70, 550, g.message, 22, Danger, 1110);
        Text(r, 70, 660, L"ESC  장부를 덮고 다시 조사", 18, Secondary);
        break;
    case Panel::Trade:
        Sheet(r, context.console, L"등가교환", L"이번 삶에 적용되는 계약");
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
        Sheet(r, context.archive, L"남겨진 기억", L"전승과 선택의 기록");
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
            Portrait(r, context.memoryBook, 1100, 417, 146);
            const auto& e = g.echoes[g.selectedEcho];
            const Cell cell = CellAt(e.memory.pos);
            const bool pinned = g.deathWaypoint && g.deathWaypoint->x == e.memory.pos.x && g.deathWaypoint->y == e.memory.pos.y;
            Text(r, 584, 553, pinned ? L"M  사망 위치 표시 해제" : L"M  미니맵에 사망 위치 표시 (×)", 20, Accent, 570);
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
                death ? context.archive : context.arrival,
                death ? L"사망의 책" : g.chapter.stage == LetterChapter::Stage::Closed ? L"두 이름의 복원" : L"배달 완료",
                death ? L"당신의 마지막 순간이 한 권의 책으로 남았어요."
                      : L"지워진 이름들이 서고의 장부에 다시 돌아왔어요.");
            if (death && context.memoryBook.texture)
                Portrait(r, context.memoryBook, 1005, 559, 305);
            else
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
                    g.chapter.stage == LetterChapter::Stage::Closed ? L"죽은 형에게는 사망 기록을, 살아 있는 동생에게는 주소를 돌려줬어요.\n다음 우편은 두 사람의 이름을 혼동하지 않을 거예요." : L"되찾은 이름으로 답장이 두 통 왔어요.\n유리새벽과 월영 정원. 같은 사람이 두 곳에 살고 있을까요?",
                    24,
                    Paper,
                    700);
            }
            Command(r, 66, 566, L"ENTER", !death && g.chapter.stage == LetterChapter::Stage::Complete ? L"두 답장 조사하기" : L"새 여정 준비", true, 370);
            Text(r, 66, 662, L"F5 저장 · 본편에서 TAB으로 기록 열기", 18, Secondary);
            break;
        }
        Sheet(r,
            death ? context.archive : context.arrival,
            death ? L"전승" : L"꿈의 문지기 격파",
            death ? L"당신의 마지막 순간을 기억하는 생명이 태어났다." : L"첫 번째 관문을 통과했다.");
        if (death && context.memoryBook.texture)
            Portrait(r, context.memoryBook, 1005, 559, 305);
        else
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
            context.console,
            load ? L"저장된 세계로 돌아갈까요?" : L"이번 삶을 마칠까요?",
            load ? L"저장 이후의 진행은 마지막 저장 상태로 돌아갑니다."
                 : L"테스트용 사망입니다. 현재 행동·감정을 가진 NPC가 생성됩니다.");
        Card(r, 64, 226, 1152, 168);
        r->Rect(64, 226, 4, 168, load ? Accent : Danger);
        Portrait(r, load ? context.logbook : context.memoryBook, 1110, 365, load ? 70.f : 90.f);
        Text(r,
            66,
            267,
            load ? L"현재 진행을 보존하려면 먼저 취소하세요."
                 : L"장비·레벨·파편은 초기화되며 이 선택은 되돌릴 수 없어요.",
            24,
            Paper,
            924);
        Command(r, 66, 445, L"ENTER", load ? L"불러오기" : L"사망 확정", true, 350);
        Command(r, 440, 445, L"ESC", L"취소", false, 300);
        break;
    }
    case Panel::Pause:
    {
        const bool compact = r->ViewportWidth() <= 800;
        Sheet(r, context.console, L"여행의 기록", L"일시정지");
        Command(r, 64, 226, L"ENTER", L"계속하기", true, 376);
        Command(r, 64, 294, L"F5", L"진행 저장", false, 376);
        Command(r, 64, 362, L"F9", L"불러오기", false, 376);
        Command(r, 64, 430, L"TAB", L"기록보관소", false, 376);
        Text(r,
            66,
            504,
            L"공격 " + std::to_wstring(g.player.power) + L" · 발사 " + Decimal(g.FireInterval()) + L"초",
            compact ? 22 : 18,
            Paper,
            365);
        Card(r, 480, 226, 736, 374);
        Text(r, 508, 246, L"조작 안내", 24);
        const wchar_t* controls[] = {L"WASD 이동 · SPACE 사격 · Q 회피",
            g.chapter.enabled ? L"E 조사·배달 · R 자동/수동 전환" : L"E 조사 · R 자동/수동 · T 꿈 전환",
            g.chapter.enabled ? L"I 주민 대화 · N 주민 수첩" : L"I 대화 · B/V 구매·판매 · P PK",
            g.chapter.enabled ? L"TAB 사망의 책·사건 기록" : L"N 주민 현황 · G 기억 조사",
            L"F6 화면 설정"};
        for (int i = 0; i < 5; ++i)
        {
            Text(r, 508, 294 + i * 37.f, controls[i], compact ? 24 : 18, Paper, 680);
        }
        Text(r, 508, 501, L"성장 · 드랍 수집", compact ? 24 : 20);
        for (int i = 0; i < 4; ++i)
        {
            const bool collected = (g.learnedDrops & (1u << i)) != 0;
            Text(r,
                508 + i * 166.f,
                540,
                std::wstring(collected ? L"✓ " : L"− ") + DropName(static_cast<DropKind>(i)),
                compact ? 22 : 17,
                collected ? Success : Secondary,
                163);
        }
        Text(r,
            66,
            538,
            L"파편 " + std::to_wstring(g.player.shards) + L" · 꿈결 " + std::to_wstring(g.cargo),
            compact ? 22 : 18,
            Paper,
            398);
        Text(r, 66, 570, g.slotStatus.empty() ? L"자동 저장 없음 · F5 저장" : g.slotStatus,
            compact ? 23 : 18, Paper, 392);
        Text(r, 508, 618, L"1  배경음악 " + std::to_wstring(GameAudio::Volume(GameAudio::Channel::Music))
            + L"%     2  효과음 " + std::to_wstring(GameAudio::Volume(GameAudio::Channel::Effects)) + L"%",
            compact ? 24 : 20, Paper, 680);
        Text(r, 66, 662, L"ESC 계속하기", compact ? 23 : 18, Secondary);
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
    Sheet(r, context.archive, L"주민 수첩", L"가장 가까운 마을 · 시간 정지");
    const float columns[] = {80, 310, 530, 680, 810, 925, 1060};
    const float widths[] = {220, 210, 135, 110, 100, 115, 135};
    const wchar_t* labels[] = {L"주민", L"현재 목표", L"체력", L"자산", L"꿈결", L"깨달음", L"약탈 성향"};
    const bool compact = r->ViewportWidth() <= 800;
    const float compactColumns[] = {80, 448, 788, 1030};
    const float compactWidths[] = {350, 322, 218, 160};
    const int columnCount = compact ? 4 : 7;
    for (int c = 0; c < columnCount; ++c)
    {
        Text(r, compact ? compactColumns[c] : columns[c], 201, labels[c], compact ? 26 : 17, Secondary, 174);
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
    const auto& population = g.villageRoster[village];
    const auto& council = g.councils[village];
    const int chief = g.Leader(village);
    constexpr int pageSize = 12;
    const int pages = (std::max)(1, (static_cast<int>(population.size()) + pageSize - 1) / pageSize);
    const int page = (std::min)(g.societyPage, pages - 1);
    Text(r, 940, 151, std::wstring(Villages()[village].name) + L" · " + std::to_wstring(population.size()) + L"명",
        18, Accent, 250);
    Text(r, 340, 146, L"[ / ] 페이지 " + std::to_wstring(page + 1) + L" / " + std::to_wstring(pages)
                        + L" · 이름 옆 숫자는 자택 주소", compact ? 22 : 16, Secondary, 580);
    for (int i = 0; i < pageSize && page * pageSize + i < static_cast<int>(population.size()); ++i)
    {
        const auto& npc = g.residents[population[page * pageSize + i]];
        const float y = 238 + i * 29.f;
        r->Rect(64, y - 2, 1152, 29, i % 2 == 0 ? Surface : Alpha(Background, .82f));
        const Color ink = npc.body.hp > 0 ? Paper : Secondary;
        const std::wstring values[] = {(npc.id - 1 == chief ? L"대표 " : L"") + npc.name + L" · " + std::to_wstring(npc.homeSlot + 1),
            IntentName(npc.intent),
            std::to_wstring(npc.body.hp) + L" / " + std::to_wstring(npc.maxHp),
            std::to_wstring(npc.wealth),
            compact ? L"" : std::to_wstring(npc.goods),
            compact ? L"" : std::to_wstring(npc.insight),
            compact ? L"" : std::to_wstring(static_cast<int>(npc.raidWeight * 100)) + L"%"};
        for (int c = 0; c < columnCount; ++c)
        {
            Text(r, compact ? compactColumns[c] : columns[c], y, values[c], compact ? 24 : 18, ink, compact ? compactWidths[c] : widths[c]);
        }
    }
    Text(r,
        66,
        602,
        g.chapter.enabled ? L"주민에게 I로 우편 소문과 마을 소식을 들으세요."
        : g.dreamEnding          ? L"꿈의 결말이 확정되었어요. 세계의 삶은 계속됩니다."
        : g.dreamEvidence == 7 ? L"분수 (350,570)에서 Z 꿈 유지 / X 떠날 권리 개방"
                               : L"기억 제단   동 (840,420)   서 (−240,420)   남 (350,1060) · G 조사",
        18,
        Accent,
        1140);
    Text(r, 66, 632, L"중앙 금고 " + std::to_wstring(council.vault) + L" · " + CraftName(village)
        + L" " + std::to_wstring(council.research) + L" · 방어 노포 " + std::to_wstring(council.ballista)
        + L" · 공성 병기 " + std::to_wstring(council.siege) + L" · 전쟁 "
        + std::to_wstring(std::count(council.relations.begin(), council.relations.end(), -1)) + L" · 협정 "
        + std::to_wstring(std::count(council.relations.begin(), council.relations.end(), 1)), 18, Paper, 1140);
    Text(r, 66, 662, g.chapter.enabled ? L"N 닫기 · I 대화 · [ / ] 페이지" : L"N 닫기    I 대화    P PK    B 구매    V 판매", 18, Secondary, 700);
    if (!g.chapter.enabled)
        Text(r, 820, 662, g.pkMode ? L"PK 활성화" : L"PK 비활성화", 18, g.pkMode ? Danger : Success, 350);
}
