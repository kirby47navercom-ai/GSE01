#include "stdafx.h"
#include "UIActors.h"
#include "SceneDrawing.h"
#include <algorithm>
#include <cmath>

using namespace SceneStyle;

void DebugStatsActor::Draw(SceneContext& context) const
{
    if (!context.showDebugStats)
    {
        return;
    }
    ScenePainter paint(context);
    paint.PanelBox(950, 465, 308, 192, Cyan);
    context.renderer->Text(962, 473, L"RENDER STATS  |  F10", Cyan, 16, 284);
    float y = 499;
    for (const auto& line : context.debugLines)
    {
        context.renderer->Text(962, y, line, White, 14, 284);
        y += 21;
    }
}

void MinimapActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    auto& game = context.game;
    auto* renderer = context.renderer;
    paint.PanelBox(1050, 116, 208, 166, Muted);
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

void HUDActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    auto& game = context.game;
    auto* renderer = context.renderer;
    const auto& heroineSprite = context.heroineSprite;
    const bool useCharacterArt = context.useCharacterArt, showPostSettings = context.showPostSettings;
    paint.PanelBox(22, 20, 1236, 76, Cyan);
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
    renderer->Text(
        968, 34, L"희망 " + std::to_wstring(game.hope) + L"  /  전승 " + std::to_wstring(game.echoes.size()), Gold, 20);
    paint.PanelBox(22, 115, 720, 46, Alpha(Cyan, .6f));
    renderer->Text(38, 125, game.Objective(), White, 17);

    paint.PanelBox(22, 169, 355, 79, Cyan);
    const std::wstring experience =
        game.player.level == MaxLifeLevel
            ? L"MAX"
            : std::to_wstring(game.player.experience) + L" / " + std::to_wstring(ExperienceForLevel(game.player.level));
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
    paint.PanelBox(22, 257, 355, 65, Violet);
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
        paint.PanelBox(22, 331, 355, 66, Red);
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

    paint.PanelBox(22, 527, 355, 123, Cyan);
    renderer->Text(39,
        538,
        L"생명 " + std::to_wstring(game.player.hp) + L" / " + std::to_wstring(game.player.maxHp) + L"    공격 "
            + std::to_wstring(game.player.power),
        White,
        18);
    renderer->Rect(40, 569, 318, 7, {.12f, .17f, .20f, 1});
    renderer->Rect(40, 569, 318.f * game.player.hp / game.player.maxHp, 7, game.player.hp < 35 ? Red : Cyan);
    renderer->Text(
        39, 587, L"파편 " + std::to_wstring(game.player.shards) + L"   감정: " + MoodName(game.player.mood), Gold, 18);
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
        paint.PanelBox(22, 467, 1236, 42, Gold);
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
        paint.PanelBox(990, 295, 268, 164, Cyan);
        renderer->Text(
            1006, 304, renderer->PostReady() ? L"HDR → SDR / F6 닫기" : L"후처리 초기화 실패 / 직접 출력", White, 15);
        renderer->Text(
            1006, 330, std::wstring(L"F1 전체 ") + state(post.enabled) + L"   F2 블룸 " + state(post.bloom), Muted, 14);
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
        renderer->Text(1006, 401, std::wstring(L"F7 캐릭터 ") + state(useCharacterArt) + L" / F8 초기화", Muted, 14);
        renderer->Text(1006,
            426,
            heroineSprite.texture ? L"캐릭터 1/1 로드 · UI 제외" : L"캐릭터 로드 실패 · 도형 사용",
            heroineSprite.texture ? Cyan : Red,
            14);
    }
}

void PanelActor::Draw(SceneContext& context) const
{
    ScenePainter paint(context);
    auto& game = context.game;
    auto* renderer = context.renderer;
    if (game.panel == Panel::None)
    {
        return;
    }
    renderer->Rect(0, 0, 1280, 720, {.01f, .015f, .025f, .78f});
    paint.PanelBox(95, 110, 1090, 493, game.panel == Panel::Death ? Gold : Cyan);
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
                L"명중 " + std::to_wstring(e.memory.hits) + L"   회피 " + std::to_wstring(e.memory.dodges) + L"   도움 "
                    + std::to_wstring(e.memory.helped) + L"   이동 "
                    + std::to_wstring(static_cast<int>(e.memory.distance)) + L" 단위");
            line(2, L"사망 지점에 NPC가 남았습니다. 새 삶에서는 대피소에서 다시 시작합니다.");
            line(3, L"레벨·장비·파편은 초기화. 파밍 학습·상자·전승은 유지, 활성 보스는 회복합니다.", Muted);
            line(4,
                L"이번 삶: Lv." + std::to_wstring(e.memory.level) + L" / 무기 +" + std::to_wstring(e.memory.weaponRank)
                    + L" / 처치 " + std::to_wstring(e.memory.kills),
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
