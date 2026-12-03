#include "stdafx.h"
#include "Game.h"
#include <algorithm>
#include <utility>

namespace LetterChapter
{
    const wchar_t* RuneName(Rune rune)
    {
        switch (rune)
        {
        case Rune::Split:
            return L"갈래탄";
        case Rune::Return:
            return L"잔향탄";
        default:
            return L"없음";
        }
    }

    const wchar_t* RouteName(Route route)
    {
        switch (route)
        {
        case Route::Shop:
            return L"상점 경유";
        case Route::Night:
            return L"야간 우편";
        default:
            return L"미선택";
        }
    }

    const wchar_t* CauseName(Cause cause)
    {
        switch (cause)
        {
        case Cause::Beast:
            return L"꿈짐승의 일격";
        case Cause::Raider:
            return L"주민의 습격";
        case Cause::Sentinel:
            return L"우편 문지기의 붉은 파동";
        case Cause::Gemini: return L"쌍둥이자리의 두 소인";
        case Cause::Abandoned:
            return L"스스로 여정을 접음";
        default:
            return L"원인 미기록";
        }
    }
}

using namespace LetterChapter;

void Game::StartLetterChapter()
{
    chapter.enabled = true;
    chunks.clear();
    Nearby();
    journal.clear();
    Notice(L"오르페가 북쪽 안개 서고 앞으로 온 편지를 들고 있어요.");
}

void Game::RestartLetterChapter()
{
    const int life = player.id;
    const bool unlock = chapter.hiddenMail;
    const bool clue = chapter.postboxClue;
    const bool fire = autoFire;
    auto history = std::move(echoes);
    auto file = std::move(savePath);
    // A new run rerolls encounters while preserving only records and preferences.
    *this = Game(CellHash({life, 13}, seed));
    StartLetterChapter();
    player.id = life;
    autoFire = fire;
    chapter.hiddenMail = unlock;
    chapter.postboxClue = clue;
    echoes = std::move(history);
    savePath = std::move(file);
}

bool Game::ChapterAllows(Vec p) const
{
    const Cell cell = CellAt(p);
    return !chapter.enabled || ContainsCell(cell.first, cell.second);
}

int Game::ReplyVillage() const { return 1 + static_cast<int>(CellHash({2, 13}, seed) & 1u); }

std::wstring Game::ReplyPostmarks() const
{
    return ReplyVillage() == 1 ? L"유리새벽 03:10 · 월영 정원 02:40" : L"유리새벽 02:40 · 월영 정원 03:10";
}

bool Game::ReadReplyWitness(const Resident& npc)
{
    if (chapter.stage != Stage::Replies) return false;
    const int town = VillageAt(player.pos);
    if ((town != 1 && town != 2) || npc.villageId != town) return false;
    if (town != ReplyVillage())
    {
        const int restored = chapter.forwarded ? 0 : (std::min)(30, player.maxHp - player.hp);
        player.hp += restored;
        chapter.forwarded = true;
        Notice(npc.name + L" · 02:40에 떠났어. 다음 주소는 " + Villages()[ReplyVillage()].name
            + L". 우편 보급 체력 +" + std::to_wstring(restored));
        return true;
    }
    std::array<bool, HomesPerVillage> occupied{};
    for (const auto& r : residents)
    {
        if (r.villageId == town) occupied[r.homeSlot] = true;
        if (r.destination == town && r.migrationSlot >= 0) occupied[r.migrationSlot] = true;
    }
    const auto vacant = std::find(occupied.begin(), occupied.end(), false);
    if (vacant == occupied.end()) return false;
    chapter.address = static_cast<int>(vacant - occupied.begin());
    chapter.stage = Stage::Address;
    Notice(npc.name + L" · 장례 뒤에도 답장이 왔어. " + std::to_wstring(chapter.address+1) + L"번 빈집 우편함에 사망 장부 사본이 있어.");
    return true;
}

Game::Destinations Game::ChapterDestinations() const
{
    switch (chapter.stage)
    {
    case Stage::Replies:
        if (chapter.forwarded) return {VillageCenter(ReplyVillage()), {}};
        return {VillageCenter(1), VillageCenter(2)};
    case Stage::Address: return {HomeDoor(ReplyVillage(), chapter.address, seed), {}};
    case Stage::Twins: return {BossSpawn, {}};
    case Stage::Letter:
        return {Sender, {}};
    case Stage::Route:
        return {Shop, Night};
    case Stage::Road:
        return {Sentinel, {}};
    default:
        return {Archive, {}};
    }
}

std::wstring Game::ChapterObjective() const
{
    switch (chapter.stage)
    {
    case Stage::Replies: return chapter.forwarded ? std::wstring(Villages()[ReplyVillage()].name) + L" 주민에게 I로 묻기" : L"유리새벽 또는 월영 정원 주민에게 I";
    case Stage::Address: return std::wstring(Villages()[ReplyVillage()].name) + L" " + std::to_wstring(chapter.address+1) + L"번 빈집 우편함 조사";
    case Stage::Twins: return bossAwake ? L"두 소인 사이에서 반격" : L"사망 장부의 동쪽 대로 조사";
    case Stage::Report: return L"안개 서고에 두 수신인의 기록 전달";
    case Stage::Closed: return L"두 수신인의 이름 복원";
    case Stage::Letter:
        return L"오르페에게 편지 받기";
    case Stage::Route:
        return L"동쪽 상점 / 북쪽 우편 신호";
    case Stage::Road:
        return bossAwake ? L"붉은 파동을 피하고 반격" : L"북쪽 길의 우편 문지기 찾기";
    case Stage::Delivery:
        return L"서고에 편지 전달";
    default:
        return L"배달 완료";
    }
}

std::wstring Game::ChapterPrompt() const
{
    const auto near = [&](Vec p)
    {
        return Length(player.pos - p) < 95 && ClearPath(player.pos, p, 4);
    };
    if (chapter.stage == Stage::Address && near(ChapterDestinations().primary)) return L"E  빈집의 사망 장부 읽기";
    if (chapter.stage == Stage::Report && near(Archive)) return L"E  두 이름을 장부에 복원";
    if (chapter.stage == Stage::Letter && near(Sender))
    {
        return L"E  오르페의 편지 읽기";
    }
    if (chapter.stage == Stage::Route && near(Shop))
    {
        return L"E  우편 상점";
    }
    if (chapter.stage == Stage::Route && near(Night))
    {
        return L"E  야간 우편 신호";
    }
    if (chapter.stage == Stage::Road && !chapter.hiddenMail && chapter.postboxClue && chapter.heardSignals == 3
        && near(Postbox))
    {
        return L"E  녹슨 우편함 조사";
    }
    if (chapter.stage == Stage::Delivery && near(Archive))
    {
        return L"E  편지 배달";
    }
    return {};
}

std::wstring Game::ChapterLetter() const
{
    return L"북쪽 마을로 떠난 사람은 있는데, 도착한 사람은 없대. 이 편지를 서고에 가져가 줘.";
}

bool Game::ChapterInteract()
{
    if (ChapterPrompt().empty())
    {
        return false;
    }
    switch (chapter.stage)
    {
    case Stage::Address:
        chapter.stage = Stage::Twins;
        Notice(L"사망 장부: 형, 02:55. 동쪽 대로, 구역 (4,0). 두 소인 사이의 종이만 타지 않았다. 그 자리에 두 번째 서명이 남았다.");
        break;
    case Stage::Report:
        panel = Panel::Ledger;
        break;
    case Stage::Closed:
        return false;

    case Stage::Letter:
        panel = Panel::Letter;
        break;
    case Stage::Route:
        panel = Length(player.pos - Shop) < 95 ? Panel::LetterShop : Panel::LetterSignal;
        break;
    case Stage::Road:
        chapter.hiddenMail = true;
        Notice(L"봉인 발견 / 보낸 이: 우편 문지기. 받는 이: 다음 계승자. 금빛 우편 인장 해금.");
        break;
    case Stage::Delivery:
        chapter.stage = Stage::Complete;
        levelOneComplete = true;
        panel = Panel::LevelComplete;
        Notice(L"배달 완료 / 서고가 지워진 시민들의 이름을 다시 기록하기 시작했어요.");
        WorldEvent(L"안개 서고의 장부에 지워진 이름이 복원됨", IncidentKind::Story, player.id, 0, 6);
        PublishVillageNews(6, L"반송 편지 도착 / 서고에서 지워진 이름을 복원하고 있어요.");
        break;
    default:
        return false;
    }
    if (panel != Panel::None)
    {
        ClearInput();
    }
    return true;
}

bool Game::ChooseChapter(int choice)
{
    if (chapter.enabled && panel == Panel::Ledger && chapter.stage == Stage::Report)
    {
        if (choice == 2)
        {
            Notice(L"기각: 형의 사망은 02:55예요. 형이 03:10 봉투에 서명할 수 없어요.");
            return true;
        }
        if (choice != 1) return false;
        chapter.stage = Stage::Closed;
        panel = Panel::LevelComplete;
        PublishVillageNews(ReplyVillage(), L"두 사람의 배달 기록이 각자의 이름으로 복원됐어요.");
        Notice(L"서고가 죽은 형의 사망 기록과 살아 있는 동생의 새 주소를 나누어 적었어요.");
        ClearInput();
        return true;
    }
    if (!chapter.enabled || choice != 1)
    {
        return false;
    }
    switch (panel)
    {
    case Panel::Letter:
        chapter.stage = Stage::Route;
        player.shards = (std::min)(1000000, player.shards + 3);
        Notice(L"우편 수당 +3파편. 두 경로 중 한 장소에서 E로 확정하세요.");
        break;
    case Panel::LetterShop:
        if (player.shards < 3)
        {
            Notice(L"3파편이 필요해요. 북쪽 야간 우편은 무료예요.");
            return true;
        }
        player.shards -= 3;
        player.hp = player.maxHp;
        chapter.route = Route::Shop;
        chapter.rune = Rune::Split;
        chapter.stage = Stage::Road;
        for (int row : {-4, -9})
        {
            auto early = chunks.find({0, row});
            if (early == chunks.end())
            {
                continue;
            }
            early->second.enemies = GenerateChunk(early->first, seed).enemies;
            if (!(early->second.hash & 1u))
            {
                early->second.enemies[1].hp = 0;
            }
        }
        Notice(L"상점 장부의 발신인 서명은 문지기예요. 유리새벽 마을에 소인을 읽는 주민이 있대요.");
        Notice(L"갈래탄 획득 / Q 대시 직후 첫 발에 보조 탄 두 발.");
        break;
    case Panel::LetterSignal:
        chapter.route = Route::Night;
        chapter.rune = Rune::Return;
        chapter.stage = Stage::Road;
        Notice(L"야간 수신 기록에 다음 계승자의 이름이 있어요. 유리새벽 주민이 숨은 우편함을 안대요.");
        Notice(L"잔향탄 획득 / 대시 뒤 첫 발은 더 멀리 닿아요.");
        break;
    default:
        return false;
    }
    panel = Panel::None;
    ClearInput();
    return true;
}

void Game::UpdateChapter(float dt)
{
    chapter.recovery = (std::max)(0.f, chapter.recovery - dt);
    if (chapter.stage == Stage::Twins)
    {
        if (!bossAwake && Length(player.pos - BossSpawn) <= 600)
        {
            boss = Enemy{};
            boss.pos = BossSpawn;
            boss.hp = BossMaxHp;
            boss.cooldown = 1;
            bossAwake = true;
            Notice(L"쌍둥이자리 · 두 소인이 동시에 떨어져요. 두 원 사이에 서면 잉크가 닿지 않아요.");
        }
        return;
    }
    if (chapter.stage != Stage::Road)
    {
        return;
    }
    if (!chapter.hiddenMail && chapter.heardSignals < 3 && Length(player.pos - Relays[chapter.heardSignals]) <= 160)
    {
        ++chapter.heardSignals;
        Notice(chapter.heardSignals == 3 && chapter.postboxClue
                   ? L"세 번째 신호 / 북쪽 길가, 녹슨 우편함의 봉인이 반응해요."
                   : L"북쪽 중계기 " + std::to_wstring(chapter.heardSignals) + L" / 편지 봉인이 짧게 빛나요.");
    }
    if (bossAwake || Length(player.pos - Sentinel) > 600)
    {
        return;
    }
    boss = Enemy{};
    boss.pos = Sentinel;
    boss.hp = BossMaxHp;
    boss.cooldown = .1f;
    bossAwake = true;
    Notice(L"우편 문지기 / 붉은 원을 Q로 피하세요. 파동 뒤 잠깐 방어가 풀려요.");
}
