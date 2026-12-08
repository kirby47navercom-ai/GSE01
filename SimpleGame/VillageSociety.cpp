#include "stdafx.h"
#include "Game.h"
#include <algorithm>
#include <limits>

namespace
{
    constexpr float ResidentSpeed = 82.f;

    bool Receive(Resident& npc, const VillageNews& news)
    {
        if (!news.serial || npc.news[news.source].serial >= news.serial)
        {
            return false;
        }
        npc.news[news.source] = news;
        npc.rumor = news.text;
        return true;
    }

    float Appeal(const Resident& npc, const VillageNews& news)
    {
        const float safety = npc.raidWeight >= .6f ? 100.f - news.safety : static_cast<float>(news.safety);
        float score = safety * .45f + news.prosperity * .25f + news.knowledge * .3f;
        if (npc.job == Vocation::Merchant)
        {
            score = news.prosperity * .7f + safety * .3f;
        }
        else if (npc.job == Vocation::Seeker)
        {
            score = news.knowledge * .7f + safety * .3f;
        }
        // A stable personal preference makes residents react differently to the same report.
        return score + (CellHash({npc.id, news.source}, 761u) % 21) * npc.openness;
    }
}

void Game::PublishVillageNews(int village, const std::wstring& detail)
{
    VillageNews news;
    news.source = village;
    news.serial = nextNewsSerial++;
    news.time = societyTime;
    int count = 0, resources = 0, healthy = 0, wisdom = 0, unrest = 0;
    for (const auto& npc : residents)
    {
        if (npc.villageId == village)
        {
            ++count;
            resources += npc.wealth + npc.goods * 4;
            healthy += npc.body.hp * 100 / npc.maxHp;
            wisdom += npc.insight;
            unrest += npc.hostility > 0 || npc.body.hp <= 0;
        }
    }
    if (!count)
    {
        return;
    }
    news.prosperity = (std::min)(100, resources / count);
    news.safety = (std::max)(0, healthy / count - unrest * 5);
    news.knowledge = (std::min)(100, wisdom / count);
    news.text = std::wstring(Villages()[village].name) + L" 소식 / 생활 " + std::to_wstring(news.prosperity)
                + L" · 안전 " + std::to_wstring(news.safety) + L" · 배움 " + std::to_wstring(news.knowledge);
    if (!detail.empty())
    {
        news.text += L" / " + detail;
    }
    for (auto& npc : residents)
    {
        if (npc.body.hp > 0 && VillageAt(npc.body.pos) == village)
        {
            Receive(npc, news);
        }
    }
    for (const auto& destination : Villages())
    {
        if (destination.id == village)
        {
            continue;
        }
        const bool inTransit = std::any_of(letters.begin(), letters.end(), [&](const VillageLetter& letter)
            { return letter.news.source == village && letter.destination == destination.id; });
        if (!inTransit)
        {
            const Vec delta = VillageCenter(destination.id) - VillageCenter(village);
            // Postal service follows the same avenues as travelers; it never delivers instantly.
            letters.push_back({news, destination.id, (std::abs(delta.x) + std::abs(delta.y)) / ResidentSpeed});
        }
    }
}

bool Game::StartMigration(Resident& npc, int destination)
{
    if (destination < 0 || destination >= VillageCount || destination == npc.villageId || npc.destination >= 0
        || npc.body.hp < npc.maxHp / 2 || npc.hostility > 0 || VillageAt(npc.body.pos) != npc.villageId
        || !npc.news[destination].serial || societyTime - npc.news[destination].time > 900)
    {
        return false;
    }
    int originPopulation = 0, destinationPopulation = 0;
    std::array<bool, HomesPerVillage> occupied{};
    for (const auto& other : residents)
    {
        originPopulation += other.villageId == npc.villageId && other.migrationSlot < 0;
        destinationPopulation += other.villageId == destination
                                 || (other.destination == destination && other.migrationSlot >= 0);
        if (other.villageId == destination)
        {
            occupied[other.homeSlot] = true;
        }
        if (other.destination == destination && other.migrationSlot >= 0)
        {
            occupied[other.migrationSlot] = true;
        }
    }
    if (originPopulation <= 45 || destinationPopulation >= 55)
    {
        return false;
    }
    if (chapter.stage == LetterChapter::Stage::Address && destination == ReplyVillage()) occupied[chapter.address] = true;
    const auto vacant = std::find(occupied.begin(), occupied.end(), false);
    if (vacant == occupied.end())
    {
        return false;
    }
    npc.destination = destination;
    npc.migrationSlot = static_cast<int>(vacant - occupied.begin());
    npc.intent = Intent::Migrate;
    npc.decisionTimer = 300;
    WorldEvent(npc.name + L" 이사 출발 → " + Villages()[destination].name + L" / 들은 소식: " + npc.news[destination].text,
        IncidentKind::Migration, npc.id, 0, npc.villageId);
    return true;
}

void Game::MoveResident(Resident& npc, Vec goal, float dt)
{
    if (Length(goal - npc.body.pos) <= 2)
    {
        return;
    }
    const Cell from = CellAt(npc.body.pos), to = CellAt(goal);
    Vec waypoint = goal;
    if (from != to || !ClearPath(npc.body.pos, goal))
    {
        const float avenueY = from.second * ChunkSize + 420;
        const float laneX = from.first * ChunkSize + 350;
        if (from.first != to.first)
        {
            waypoint = std::abs(npc.body.pos.y - avenueY) > 1
                           ? Vec{npc.body.pos.x, avenueY}
                           : Vec{to.first * ChunkSize + 350, avenueY};
        }
        else if (from.second != to.second)
        {
            waypoint = std::abs(npc.body.pos.x - laneX) > 1
                           ? (std::abs(npc.body.pos.y - avenueY) > 1 ? Vec{npc.body.pos.x, avenueY}
                                                                 : Vec{laneX, avenueY})
                           : Vec{laneX, to.second * ChunkSize + 420};
        }
        else
        {
            waypoint = std::abs(npc.body.pos.x - laneX) > 1 ? Vec{laneX, npc.body.pos.y} : Vec{laneX, goal.y};
        }
    }
    const Vec delta = waypoint - npc.body.pos;
    Move(npc.body.pos, Unit(delta) * (std::min)(Length(delta), ResidentSpeed * dt));
}

const wchar_t* CraftName(int village)
{
    static const wchar_t* names[] = {L"제철", L"활 제작", L"농경", L"단조", L"노포", L"공성술", L"방벽"};
    return names[village];
}

int Game::Leader(int village) const
{
    int best = -1;
    for (int index : villageRoster[village])
    {
        const auto& npc = residents[index];
        if (npc.body.hp > 0 && (best < 0 || npc.insight > residents[best].insight ||
            (npc.insight == residents[best].insight && npc.id < residents[best].id))) best = index;
    }
    return best;
}

void Game::RaidVault(Resident& raider, int target)
{
    auto& home = councils[raider.villageId];
    auto& town = councils[target];
    if (town.relations[raider.villageId] != -1 || raider.body.hp <= 0) return;
    const int index = Leader(target);
    const bool guarded = index >= 0 && Length(residents[index].body.pos - VillageCenter(target)) < 170;
    const int breach = raider.weapon + home.siege * 4;
    if (guarded && home.siege > 0) HurtResident(residents[index], home.siege * 8, &raider);
    const int defense = town.ballista * 6 + (target == 6 ? town.research : 0)
        + (guarded && residents[index].body.hp > 0 ? 12 + residents[index].weapon : 0);
    if (guarded && residents[index].body.hp > 0) residents[index].WearWeapon();
    raider.WearWeapon();
    if (defense > breach) HurtResident(raider, defense - breach);
    int loot = 0;
    if (raider.body.hp > 0)
    {
        loot = (std::min)({town.vault, (std::max)(0, 18 + breach - defense), 1000000 - raider.wealth});
        town.vault -= loot;
        raider.wealth += loot;
    }
    const auto news = raider.name + L" 중앙 금고 습격 · 약탈 " + std::to_wstring(loot);
    WorldEvent(news, IncidentKind::Violence, raider.id, 0, target);
    PublishVillageNews(target, news);
}

void Game::CouncilSession()
{
    season = season % 1000000 + 1;
    for (int v = 0; v < VillageCount; ++v)
    {
        auto& town = councils[v];
        const int chief = Leader(v);
        if (chief < 0) continue;
        auto& leader = residents[chief];
        for (int index : villageRoster[v])
        {
            auto& npc = residents[index];
            if (npc.body.hp <= 0) continue;
            const int tax = (std::min)({3, npc.wealth / 5, 1000000 - town.vault});
            npc.wealth -= tax;
            town.vault += tax;
            if (v == 2) npc.body.hp = (std::min)(npc.maxHp, npc.body.hp + town.research);
        }
        const int cost = 24 + 8 * town.research;
        if (town.research < 12 && town.vault >= cost)
        {
            town.vault -= cost;
            ++town.research;
        }
        if (town.vault >= 12 && town.research > 0 && (leader.weapon < town.research || leader.durability == 0))
        {
            town.vault -= 12;
            leader.weapon = (std::max)(leader.weapon, town.research);
            leader.durability = 12 + town.research * (v == 3 ? 4 : 2);
        }
        if (town.vault >= 36 && town.ballista < (town.research + (v == 4 ? 2 : 0)) / 3)
        {
            town.vault -= 36;
            ++town.ballista;
        }
        if (town.vault >= 36 && town.siege < (town.research + (v == 5 ? 2 : 0)) / 3)
        {
            town.vault -= 36;
            ++town.siege;
        }
        if (sovereignVillage == v)
        {
            const int loss = (std::min)(town.vault, 36 - 3 * town.ballista);
            town.vault -= loss;
            const auto report = std::wstring(Villages()[v].name) + L" 마왕 재해 · 구호비 " + std::to_wstring(loss);
            WorldEvent(report, IncidentKind::Society, 0, 0, v);
            PublishVillageNews(v, report);
        }
    }
    const uint32_t roll = CellHash({season, 73}, seed);
    const int origin = roll % VillageCount;
    const int target = (origin + 1 + (roll / VillageCount) % (VillageCount - 1)) % VillageCount;
    if (Leader(origin) >= 0 && Leader(target) >= 0)
    {
        int& relation = councils[origin].relations[target];
        const bool betrayal = relation == 1;
        relation = relation == -1 ? 1 : -1;
        councils[target].relations[origin] = relation;
        const auto news = std::wstring(Villages()[origin].name) + L" → " + Villages()[target].name
            + (relation == 1 ? L" 평화협정 체결" : betrayal ? L" 평화협정 파기 · 기습" : L" 선전포고");
        WorldEvent(news, IncidentKind::Society, 0, 0, origin);
        PublishVillageNews(origin, news);
        if (relation == -1)
            for (int index : villageRoster[origin])
            {
                auto& npc = residents[index];
                if (npc.job != Vocation::Raider || npc.destination >= 0 || npc.body.hp < npc.maxHp / 2) continue;
                npc.destination = target;
                break;
            }
    }
    if (season % 3 != 0) return;
    const bool calamity = season % 24 == 0 && sovereignVillage < 0;
    const int v = roll % VillageCount;
    Cell field = Villages()[v].cell;
    field.first += 3;
    auto it = chunks.find(field);
    if (it == chunks.end()) it = chunks.emplace(field, GenerateChunk(field, seed)).first;
    auto& enemy = it->second.enemies[calamity ? 1 : 0];
    if (enemy.threat != 0) return;
    enemy.threat = calamity ? 2 : 1;
    if (calamity) sovereignVillage = v;
    enemy.hp = enemy.FieldHealth();
    enemy.respawn = 0;
    const auto news = std::wstring(Villages()[v].name) + (calamity ? L" 동부 사냥터 · 마왕 강림" : L" 동부 사냥터 · 필드 보스 출현");
    WorldEvent(news, IncidentKind::Hunt, 0, 0, v);
    PublishVillageNews(v, news);
    Notice(news);
}

void Game::UpdateVillageSociety(float dt)
{
    councilTimer -= dt;
    if (councilTimer <= 0)
    {
        councilTimer += 60;
        CouncilSession();
    }
    for (auto it = letters.begin(); it != letters.end();)
    {
        it->remaining -= dt;
        if (it->remaining > 0)
        {
            ++it;
            continue;
        }
        bool delivered = false;
        for (auto& npc : residents)
        {
            if (npc.body.hp > 0 && VillageAt(npc.body.pos) == it->destination)
            {
                Receive(npc, it->news);
                delivered = true;
            }
        }
        if (!delivered)
        {
            it->remaining = 5;
            ++it;
            continue;
        }
        WorldEvent(std::wstring(Villages()[it->destination].name) + L" 편지 도착 / " + it->news.text,
            IncidentKind::Letter, 0, 0, it->destination);
        it = letters.erase(it);
    }
    newsTimer -= dt;
    if (newsTimer <= 0)
    {
        newsTimer = 60;
        for (const auto& village : Villages())
        {
            PublishVillageNews(village.id);
        }
    }
    socialTimer -= dt;
    for (auto& npc : residents)
    {
        npc.decisionTimer = (std::max)(0.f, npc.decisionTimer - dt);
        npc.visitTimer = (std::max)(0.f, npc.visitTimer - dt);
    }
    if (socialTimer > 0)
    {
        return;
    }
    socialTimer = 5;
    for (auto& npc : residents)
    {
        if (npc.body.hp <= 0)
        {
            continue;
        }
        // News crosses villages only in posted letters or in a nearby person's memory.
        for (auto& listener : residents)
        {
            if (listener.id == npc.id || listener.body.hp <= 0 || Length(listener.body.pos - npc.body.pos) > 120)
            {
                continue;
            }
            bool shared = false;
            for (const auto& news : npc.news)
            {
                if (news.serial && societyTime - news.time <= 900)
                {
                    shared = Receive(listener, news) || shared;
                }
            }
            if (shared)
            {
                WorldEvent(npc.name + L" → " + listener.name + L" 소식 전달", IncidentKind::Rumor,
                    npc.id, listener.id, VillageAt(listener.body.pos));
            }
        }
        if (npc.destination >= 0 || npc.hostility > 0 || npc.body.hp < npc.maxHp / 2)
        {
            continue;
        }
        if (npc.decisionTimer <= 0 && VillageAt(npc.body.pos) == npc.villageId)
        {
            npc.decisionTimer = 90 + npc.id % 90;
            const auto& local = npc.news[npc.villageId];
            int best = -1;
            float score = local.serial ? Appeal(npc, local) + 4 + (1 - npc.openness) * 8
                                      : std::numeric_limits<float>::max();
            for (const auto& news : npc.news)
            {
                if (news.serial && news.source != npc.villageId && societyTime - news.time <= 900
                    && Appeal(npc, news) > score)
                {
                    best = news.source;
                    score = Appeal(npc, news);
                }
            }
            if (best >= 0 && StartMigration(npc, best))
            {
                continue;
            }
        }
        if (npc.visitTimer <= 0 && VillageAt(npc.body.pos) == npc.villageId && npc.job == Vocation::Merchant)
        {
            const int step = 1 + (npc.id + static_cast<int>(societyTime / 60)) % (VillageCount - 1);
            npc.destination = (npc.villageId + step) % VillageCount;
            npc.visitTimer = 300;
            npc.intent = Intent::Visit;
            WorldEvent(npc.name + L" 방문 출발 → " + Villages()[npc.destination].name,
                IncidentKind::Society, npc.id, 0, npc.villageId);
        }
    }
}
