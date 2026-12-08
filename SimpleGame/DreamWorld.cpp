#include "stdafx.h"
#include "Game.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <windows.h>

const wchar_t* JobName(Vocation job)
{
    const wchar_t* names[] = {L"사냥꾼", L"약탈자", L"상인", L"구도자"};
    return names[static_cast<int>(job)];
}

const wchar_t* IntentName(Intent intent)
{
    const wchar_t* names[] = {L"자택 회복", L"여행", L"사냥", L"약탈", L"시장 거래", L"명상", L"꿈 재형성",
        L"마을 방문·소식 전달", L"이사 중"};
    return names[static_cast<int>(intent)];
}

const std::array<Village, VillageCount>& Villages()
{
    // Adjacent town edges are 12160 units apart: 59.3 seconds at the base walk speed.
    static const std::array<Village, VillageCount> villages{{{0, L"몽유 마을", {0, 0}, L"안온한 꿈 · 닫힌 계약"},
        {1, L"유리새벽", {24, 0}, L"빛의 축제 · 감춰진 균열"},
        {2, L"월영 정원", {-24, 0}, L"달빛 정원 · 기억과 명상"},
        {3, L"별무리 시장", {0, 22}, L"꿈의 교역 · 번영과 욕망"},
        {4, L"잔향 극장", {24, 22}, L"끝없는 공연 · 잃어버린 이름"},
        {5, L"새벽 항구", {-24, 22}, L"떠나는 꿈 · 불완전한 희망"},
        {6, L"안개 서고", {0, -22}, L"기록과 편지 · 열린 길"}}};
    return villages;
}

int VillageAt(Vec pos)
{
    for (const auto& village : Villages())
    {
        const Cell cell = CellAt(pos);
        if (std::abs(cell.first - village.cell.first) <= 2 && std::abs(cell.second - village.cell.second) <= 1)
        {
            return village.id;
        }
    }
    return -1;
}

Vec VillageCenter(int village)
{
    const Cell cell = Villages()[village].cell;
    return {cell.first * ChunkSize + 320, cell.second * ChunkSize + 420};
}

int HouseSlot(Cell cell, int building)
{
    const int village = VillageAt({cell.first * ChunkSize + 320, cell.second * ChunkSize + 420});
    if (village < 0 || building < 0 || building >= 4)
    {
        return -1;
    }
    const Cell anchor = Villages()[village].cell;
    return ((cell.second - anchor.second + 1) * 5 + cell.first - anchor.first + 2) * 4 + building;
}

Vec HomeDoor(int village, int slot, uint32_t seed)
{
    const Cell anchor = Villages()[village].cell;
    const int plot = slot / 4;
    const auto building = Buildings({anchor.first - 2 + plot % 5, anchor.second - 1 + plot / 5}, seed)[slot % 4];
    return building.center + Vec{0, (slot % 4 < 2 ? 1.f : -1.f) * (building.d * .5f + 32)};
}

bool Game::InTown(Vec pos) const
{
    return VillageAt(pos) >= 0;
}

void Game::RebuildVillageRoster()
{
    for (auto& roster : villageRoster) roster.clear();
    for (int i = 0; i < static_cast<int>(residents.size()); ++i)
        villageRoster[residents[i].villageId].push_back(i);
}

void Game::RebuildResidentCells()
{
    for (auto it = residentCells.begin(); it != residentCells.end();)
    {
        if (it->second.empty())
            it = residentCells.erase(it);
        else
        {
            it->second.clear();
            ++it;
        }
    }
    for (size_t i = 0; i < residents.size(); ++i)
        residentCells[CellAt(residents[i].body.pos)].push_back(static_cast<int>(i));
}

void Game::InitResidents()
{
    residents.clear();
    residents.reserve(ResidentCount);
    letters.clear();
    nextNewsSerial = 1;
    newsTimer = socialTimer = 0;
    const wchar_t* names[] = {L"루미아",
        L"카이렌",
        L"세린",
        L"아벨",
        L"리오나",
        L"노엘",
        L"미레아",
        L"에단",
        L"엘리",
        L"시온",
        L"유나",
        L"레온"};
    const wchar_t* families[] = {L"벨", L"아르", L"루나", L"에스", L"베일", L"오르", L"미르"};
    std::array<int, VillageCount> slots{};
    for (int i = 0; i < ResidentCount; ++i)
    {
        Resident npc;
        npc.id = i + 1;
        // Keep the old 72 identities and names stable when extending the population.
        npc.villageId = i < 72 ? i / 12 : (i - 72 < 228 ? (i - 72) / 38 : 6);
        npc.homeSlot = slots[npc.villageId]++;
        npc.name = std::wstring(names[i % 12]) + (i < 72 ? L"" : std::wstring(names[(i / 12) % 12]))
                   + L" " + families[npc.villageId];
        npc.job = static_cast<Vocation>(i % 4);
        npc.home = HomeDoor(npc.villageId, npc.homeSlot, seed);
        npc.body.pos = npc.home;
        npc.body.hp = npc.maxHp;
        npc.wealth = npc.job == Vocation::Merchant ? 90 : 20;
        npc.goods = npc.job == Vocation::Merchant ? 8 : 0;
        npc.raidWeight = npc.job == Vocation::Raider ? .85f : .05f;
        npc.timer = (i % 12) * .3f;
        npc.openness = .15f + (CellHash({npc.id, 17}, seed) % 76) / 100.f;
        npc.decisionTimer = 90.f + i % 90;
        npc.visitTimer = 120.f + i % 180;
        residents.push_back(npc);
    }
    RebuildVillageRoster();
    RebuildResidentCells();
}

void Game::WorldEvent(const std::wstring& text, IncidentKind kind, int actor, int target, int village)
{
    static uint64_t nextIncidentId = 0; // Monotonic across save loads in this process.
    incidents.push_back({++nextIncidentId, societyTime, kind, actor, target, village, text});
    if (incidents.size() > 256)
    {
        incidents.erase(incidents.begin());
    }
    ++societyEvents;
    worldEvents.push_back(std::to_wstring(static_cast<int>(societyTime)) + L"s " + text);
    if (worldEvents.size() > 6)
    {
        worldEvents.erase(worldEvents.begin());
    }
}

const Resident* Game::NearestResident(float radius) const
{
    const Resident* result = nullptr;
    for (const auto& npc : residents)
    {
        const float distance = Length(npc.body.pos - player.pos);
        if (npc.body.hp > 0 && distance < radius && ClearPath(player.pos, npc.body.pos))
        {
            result = &npc;
            radius = distance;
        }
    }
    return result;
}

void Game::HurtResident(Resident& npc, int damage, Resident* attacker, bool byPlayer)
{
    if (npc.body.hp <= 0 || damage <= 0)
    {
        return;
    }
    if (season && npc.id - 1 == Leader(npc.villageId) && InTown(npc.body.pos))
        damage = (std::max)(1, damage - 3 - councils[npc.villageId].research);
    npc.body.hp = (std::max)(0, npc.body.hp - damage);
    npc.body.flash = .2f;
    if (byPlayer)
    {
        npc.hostility = 15;
    }
    if (npc.body.hp != 0)
    {
        WorldEvent(npc.name + L" 피격 / 체력 " + std::to_wstring(npc.body.hp),
            IncidentKind::Violence,
            byPlayer ? -1 : (attacker ? attacker->id : 0),
            npc.id,
            VillageAt(npc.body.pos));
        return;
    }
    const int loot = npc.wealth / 2;
    npc.wealth -= loot;
    if (attacker)
    {
        attacker->wealth = (std::min)(1000000, attacker->wealth + loot);
        attacker->goods = (std::min)(100, attacker->goods + npc.goods);
        attacker->victories = (std::min)(1000000, attacker->victories + 1);
    }
    if (byPlayer)
    {
        player.shards = (std::min)(1000000, player.shards + loot);
        cargo = (std::min)(100, cargo + npc.goods);
        player.mood = Mood::Anger;
    }
    npc.goods = 0;
    npc.timer = 25;
    npc.intent = Intent::Reform;
    WorldEvent(npc.name + L" 꿈체 붕괴 / 자산 " + std::to_wstring(loot) + L" 이전",
        IncidentKind::Violence,
        byPlayer ? -1 : (attacker ? attacker->id : 0),
        npc.id,
        VillageAt(npc.body.pos));
    for (auto& witness : residents)
    {
        if (witness.id != npc.id && witness.body.hp > 0 && Length(witness.body.pos - npc.body.pos) < 350)
        {
            witness.rumor = npc.name + L"의 꿈체가 무너졌다는 목격담";
            WorldEvent(
                witness.name + L": " + witness.rumor, IncidentKind::Rumor, witness.id, npc.id, witness.villageId);
        }
    }
    const int village = VillageAt(npc.body.pos);
    if (village >= 0)
    {
        PublishVillageNews(village, npc.name + L" 꿈체 붕괴 목격담");
    }
}

void Game::UpdateResidents(float dt)
{
    societyTime += dt;
    UpdateVillageSociety(dt);
    static const auto huntingCells = []
    {
        std::vector<Cell> cells;
        for (const auto& village : Villages())
        {
            for (int side : {-3, 3})
            {
                const Cell cell{village.cell.first + side, village.cell.second};
                if (std::find(cells.begin(), cells.end(), cell) == cells.end())
                {
                    cells.push_back(cell);
                }
            }
        }
        return cells;
    }();
    // Tick only society hunting grounds, never every visited chunk each simulation frame.
    if (!chapter.enabled || season > 0)
    {
        for (const Cell cell : huntingCells)
        {
            if (!chunks.count(cell) || std::find(active.begin(), active.end(), cell) != active.end())
                continue;
            for (auto& enemy : chunks.at(cell).enemies)
            {
                if (enemy.hp <= 0)
                {
                    enemy.respawn = (std::max)(0.f, enemy.respawn - dt);
                    if (enemy.respawn == 0)
                    {
                        enemy.hp = enemy.FieldHealth();
                    }
                }
            }
        }
    }
    RebuildResidentCells();
    std::array<int, VillageCount> guards;
    guards.fill(-1);
    for (int v = 0; v < VillageCount; ++v)
        if (std::find(councils[v].relations.begin(), councils[v].relations.end(), -1) != councils[v].relations.end())
            guards[v] = Leader(v);
    // Fixed population stays simulated even outside the visible chunk set.
    const auto updateCell = [&](Resident& npc, Cell before)
    {
        const Cell after = CellAt(npc.body.pos);
        if (before == after)
            return;
        const int index = static_cast<int>(&npc - residents.data());
        auto& old = residentCells.at(before);
        old.erase(std::find(old.begin(), old.end(), index));
        residentCells[after].push_back(index);
    };
    for (auto& npc : residents)
    {
        const Cell before = CellAt(npc.body.pos);
        npc.timer = (std::max)(0.f, npc.timer - dt);
        npc.hostility = (std::max)(0.f, npc.hostility - dt);
        npc.body.flash = (std::max)(0.f, npc.body.flash - dt);
        if (npc.body.hp <= 0)
        {
            if (npc.timer <= 0)
            {
                npc.body.pos = npc.home;
                updateCell(npc, before);
                npc.body.hp = npc.maxHp;
                npc.hostility = 0;
                npc.intent = Intent::Travel;
                WorldEvent(npc.name + L" 마을에서 꿈체 재형성", IncidentKind::Rebirth, npc.id, 0, npc.villageId);
            }
            continue;
        }
        if (npc.destination >= 0 && npc.body.hp >= npc.maxHp / 2 && npc.hostility <= 0)
        {
            npc.intent = npc.migrationSlot >= 0 ? Intent::Migrate : Intent::Visit;
            const Vec destination = npc.migrationSlot >= 0 ? HomeDoor(npc.destination, npc.migrationSlot, seed)
                                                         : VillageCenter(npc.destination) + Vec{30, 0};
            if (Length(npc.body.pos - destination) <= 8)
            {
                if (npc.migrationSlot >= 0)
                {
                    const int origin = npc.villageId;
                    npc.villageId = npc.destination;
                    RebuildVillageRoster();
                    npc.homeSlot = npc.migrationSlot;
                    npc.home = destination;
                    npc.destination = npc.migrationSlot = -1;
                    npc.decisionTimer = 300;
                    npc.visitTimer = 180;
                    WorldEvent(npc.name + L" 이사 완료 / " + Villages()[origin].name + L" → "
                                   + Villages()[npc.villageId].name + L" · " + std::to_wstring(npc.homeSlot + 1) + L"번 집",
                        IncidentKind::Migration, npc.id, 0, npc.villageId);
                }
                else
                {
                    const int visited = npc.destination;
                    if (visited != npc.villageId && npc.job == Vocation::Raider)
                        RaidVault(npc, visited);
                    for (auto& listener : residents)
                    {
                        if (listener.id == npc.id || listener.body.hp <= 0 || VillageAt(listener.body.pos) != visited)
                        {
                            continue;
                        }
                        for (int source = 0; source < VillageCount; ++source)
                        {
                            if (listener.news[source].serial > npc.news[source].serial)
                            {
                                npc.news[source] = listener.news[source];
                            }
                            else if (npc.news[source].serial > listener.news[source].serial)
                            {
                                listener.news[source] = npc.news[source];
                                listener.rumor = npc.news[source].text;
                            }
                        }
                    }
                    WorldEvent(npc.name + L" 마을 방문·소식 전달 / " + Villages()[visited].name,
                        IncidentKind::Rumor, npc.id, 0, visited);
                    npc.destination = visited == npc.villageId ? -1 : npc.villageId;
                    npc.visitTimer = 300;
                }
            }
            else
            {
                MoveResident(npc, destination, dt);
                updateCell(npc, before);
            }
            continue;
        }
        Vec goal = npc.home;
        const Cell homeCell = Villages()[npc.villageId].cell;
        const Vec base{homeCell.first * ChunkSize, homeCell.second * ChunkSize};
        const bool recovery = npc.body.hp < npc.maxHp / 2 || (npc.intent == Intent::Rest && npc.body.hp < npc.maxHp)
                              || (societyTime > 10 && static_cast<int>(societyTime + npc.id * 7) % 240 < 25);
        if (recovery)
        {
            npc.intent = Intent::Rest;
            if (Length(npc.body.pos - npc.home) < 35 && npc.timer <= 0)
            {
                npc.body.hp = (std::min)(npc.maxHp, npc.body.hp + 15);
                npc.timer = 1;
            }
        }
        else if (guards[npc.villageId] == npc.id - 1 && npc.hostility <= 0)
        {
            npc.intent = Intent::Rest;
            goal = VillageCenter(npc.villageId);
        }
        else if (npc.hostility > 0 && Length(player.pos - npc.body.pos) < 380)
        {
            npc.intent = Intent::Raid;
            goal = player.pos;
        }
        else if (npc.goods >= 3 && npc.job != Vocation::Merchant)
        {
            npc.intent = Intent::Trade;
            goal = base + Vec{430, 420};
            if (InTown(npc.body.pos) && npc.timer <= 0)
            {
                for (auto& buyer : residents)
                {
                    if (buyer.villageId == npc.villageId && buyer.job == Vocation::Merchant && buyer.body.hp > 0
                        && buyer.wealth >= 6 && buyer.goods < 100 && Length(buyer.body.pos - npc.body.pos) < 160)
                    {
                        buyer.wealth -= 6;
                        ++buyer.goods;
                        npc.wealth = (std::min)(1000000, npc.wealth + 6);
                        --npc.goods;
                        npc.timer = 1.5f;
                        WorldEvent(npc.name + L" → " + buyer.name + L" 꿈결 1개 / 6파편",
                            IncidentKind::Trade,
                            npc.id,
                            buyer.id,
                            npc.villageId);
                        break;
                    }
                }
            }
        }
        else if (npc.job == Vocation::Merchant)
        {
            npc.intent = Intent::Trade;
            goal = base + Vec{430.f + (npc.id % 4) * 18, 420.f + (npc.id % 3) * 18};
            if (npc.timer <= 0 && npc.goods > 0)
            {
                // Explicit external demand; currency source is logged rather than disguised as a transfer.
                --npc.goods;
                npc.wealth = (std::min)(1000000, npc.wealth + 8);
                npc.timer = 6;
                WorldEvent(
                    L"외부 꿈 여행자 주문 / " + npc.name + L" +8파편", IncidentKind::Trade, npc.id, 0, npc.villageId);
            }
        }
        else
        {
            goal = base + Vec{npc.id % 2 ? 2100.f : -1500.f, 420.f + (npc.id % 3) * 35};
            // Avoid a neighboring village's sanctuary when choosing hunting grounds.
            if (InTown(goal))
            {
                goal = base + Vec{350, -220};
            }
            npc.intent = npc.job == Vocation::Hunter ? Intent::Hunt : Intent::Meditate;
            if (npc.raidWeight >= .6f)
            {
                npc.intent = Intent::Raid;
                Resident* victim = nullptr;
                VisitNearbyResidents(npc.body.pos, 500, [&](Resident& other, int)
                {
                    if (&other != &npc && other.body.hp > 0 && !InTown(other.body.pos) && other.wealth > 0
                        && Length(other.body.pos - npc.body.pos) < 500 && (!victim || other.wealth > victim->wealth
                            || (other.wealth == victim->wealth && other.id < victim->id)))
                    {
                        victim = &other;
                    }
                });
                if (victim)
                {
                    goal = victim->body.pos;
                    if (Length(goal - npc.body.pos) < 65 && npc.timer <= 0 && ClearPath(npc.body.pos, goal))
                    {
                        HurtResident(*victim, 18 + npc.weapon * 2, &npc);
                        npc.WearWeapon();
                        npc.body.hp = (std::max)(1, npc.body.hp - 5);
                        npc.timer = 1;
                    }
                }
                else if (!InTown(player.pos) && player.shards > 0 && Length(player.pos - npc.body.pos) < 300)
                {
                    goal = player.pos;
                }
            }
            else if (npc.job == Vocation::Hunter)
            {
                const Cell cell = CellAt(goal);
                // Chapter encounters are generated only by Nearby; background hunters
                // must not add sandbox chunks that the v6 reader rejects.
                if ((!chapter.enabled || season > 0) && !chunks.count(cell))
                {
                    chunks.emplace(cell, GenerateChunk(cell, seed));
                }
                const auto hunting = chunks.find(cell);
                if (hunting != chunks.end())
                {
                    auto& pack = hunting->second.enemies;
                    for (size_t slot = 0; slot < pack.size(); ++slot)
                    {
                        auto& enemy = pack[pack[1].threat == 2 ? 1 - slot : slot];
                        if (enemy.hp <= 0)
                        {
                            continue;
                        }
                        goal = enemy.pos;
                        if (Length(goal - npc.body.pos) < 170 && npc.timer <= 0 && ClearPath(npc.body.pos, goal))
                        {
                            const auto& town = councils[npc.villageId];
                            const int skill = (std::min)(30, npc.victories / 2);
                            const int accuracy = (std::min)(100, 80 + skill + town.research * (npc.villageId == 1 ? 2 : 1));
                            const int roll = CellHash({npc.id, static_cast<int>(societyTime * 2)}, seed) % 100;
                            const bool landed = enemy.rank == 0 || roll < accuracy;
                            if (landed)
                                Hit(enemy, 20 + skill + npc.weapon * 3 + (npc.villageId == 0 ? town.research : 0), false);
                            npc.WearWeapon();
                            npc.timer = .9f;
                            if (landed && enemy.threat == 2 && enemy.hp == 1 && season >= 36 && npc.victories >= 15)
                            {
                                enemy.threat = 0;
                                enemy.hp = 0;
                                enemy.rank = (std::max)(1, enemy.rank);
                                enemy.respawn = 18;
                                sovereignVillage = -1;
                                Notice(npc.name + L" 마왕 격퇴 · 동부 사냥터 해방");
                                WorldEvent(message, IncidentKind::Hunt, npc.id, 0, npc.villageId);
                                break;
                            }
                            else if (enemy.hp > 0 && (enemy.rank || enemy.threat))
                                HurtResident(npc, enemy.FieldDamage() / 3);
                            else npc.body.hp = (std::max)(1, npc.body.hp - 4);
                            if (enemy.hp == 0)
                            {
                                npc.goods = (std::min)(100, npc.goods + 1);
                                npc.maxHp = (std::min)(180, npc.maxHp + 2);
                                npc.victories = (std::min)(1000000, npc.victories + 1);
                                enemy.rank = (std::max)(enemy.rank, (std::min)(40, npc.victories / 3));
                                if (npc.victories % 3 == 0)
                                {
                                    npc.weapon = (std::max)(npc.weapon, (std::min)(12, 1 + npc.victories / 4));
                                    npc.durability = 12 + town.research * (npc.villageId == 3 ? 4 : 2);
                                }
                                WorldEvent(npc.name + (npc.victories % 3 == 0 ? L" 사냥 성공 · 무기 습득" : L" 사냥 성공 · 꿈결 획득"),
                                    IncidentKind::Hunt,
                                    npc.id,
                                    0,
                                    npc.villageId);
                            }
                        }
                        break;
                    }
                }
            }
            else if (Length(goal - npc.body.pos) < 35 && npc.timer <= 0)
            {
                npc.insight = (std::min)(1000000, npc.insight + 1);
                npc.goods = (std::min)(100, npc.goods + 1);
                npc.timer = 5;
                WorldEvent(npc.name + L" 기억의 정원에서 깨달음+1", IncidentKind::Insight, npc.id, 0, npc.villageId);
            }
        }
        if (npc.intent == Intent::Raid && Length(player.pos - npc.body.pos) < 65 && npc.timer <= 0
            && (!InTown(player.pos) || npc.hostility > 0) && ClearPath(npc.body.pos, player.pos))
        {
            npc.timer = 1;
            if (!EvadesHit())
            {
                const int stolen = (std::min)(3, player.shards);
                player.shards -= stolen;
                npc.wealth = (std::min)(1000000, npc.wealth + stolen);
                player.hp = (std::max)(0, player.hp - 12 - npc.weapon * 2);
                npc.WearWeapon();
                WorldEvent(npc.name + L" 플레이어 습격 / " + std::to_wstring(stolen) + L"파편 약탈",
                    IncidentKind::Violence,
                    npc.id,
                    -1,
                    VillageAt(player.pos));
                invulnerable = .5f;
                if (player.hp == 0)
                {
                    Die(LetterChapter::Cause::Raider);
                    return;
                }
            }
        }
        if (npc.body.hp <= 0) continue;
        MoveResident(npc, goal, dt);
        updateCell(npc, before);
    }
}

void Game::DreamAction(unsigned char key)
{
    if (key == 'i')
    {
        if (const auto* npc = NearestResident(130))
        {
            if (chapter.enabled && ReadReplyWitness(*npc)) return;
            const auto describeNews = [&](const VillageNews& news)
            {
                const int age = static_cast<int>((societyTime - news.time) / 60.f);
                return std::wstring(Villages()[news.source].name) + L" 발신 · "
                    + (age > 0 ? std::to_wstring(age) + L"분 전" : std::wstring(L"방금")) + L" / " + news.text;
            };
            if (chapter.enabled)
            {
                if (chapter.stage == LetterChapter::Stage::Road && !chapter.postboxClue
                    && VillageAt(player.pos) == 1 && npc->villageId == 1)
                {
                    chapter.postboxClue = true;
                    Notice(npc->name + L" · 세 번째 중계기에서 북쪽으로 조금 더 가. 녹슨 우편함에 숨은 소인이 있어.");
                    return;
                }
                const auto news = std::max_element(npc->news.begin(),
                    npc->news.end(),
                    [](const VillageNews& a, const VillageNews& b)
                    {
                        return a.serial < b.serial;
                    });
                const wchar_t* voices[] = {L"길 위에선 소식부터 챙겨.",
                    L"내가 들은 건 여기까지야.",
                    L"시장에 도착한 최신 소식이야.",
                    L"기록에 남겨둘 만한 이야기야."};
                Notice(npc->name + L" · " + voices[static_cast<int>(npc->job)]
                       + (news->serial ? L" " + describeNews(*news) : L" 아직 받은 편지는 없어."));
                return;
            }
            const wchar_t* words[] = {L"꿈짐승을 사냥해 몸을 단련하지. 전리품은 마을 상인이 사 줘.",
                L"이 꿈에도 배고픔은 남아. 밖에선 네 파편을 지키는 게 좋을걸.",
                L"행복도 재고가 있어. B로 회복을 사고 V로 꿈결을 팔아 봐.",
                L"동쪽과 서쪽, 남쪽의 기억을 읽어 봐. 안온함보다 선택이 필요할지도 몰라."};
            const VillageNews* rumorSource = nullptr;
            for (const auto& item : npc->news)
                if (item.serial && item.text == npc->rumor && (!rumorSource || item.serial > rumorSource->serial))
                    rumorSource = &item;
            Notice(npc->name + L" · " + JobName(npc->job) + L": "
                   + (dreamEnding == 2 ? L"떠날 권리를 얻었어. 머무는 것도 이제 내 선택이지."
                                       : words[static_cast<int>(npc->job)])
                   + L" / 집: " + Villages()[npc->villageId].name + L" " + std::to_wstring(npc->homeSlot + 1)
                   + L"번" + (npc->rumor.empty() ? L"" : L" / " + (rumorSource ? describeNews(*rumorSource) : npc->rumor)));
        }
        else
        {
            Notice(L"주민 가까이에서 I로 이야기하세요.");
        }
        return;
    }
    if (key == 'p')
    {
        pkMode = !pkMode;
        autoFire = false;
        projectiles.clear();
        Notice(
            pkMode ? L"PK ON / SPACE로 주민 공격 가능. 마을 안에서도 반격당합니다." : L"PK OFF / R로 자동 사격 복구");
        return;
    }
    if (key == 'b' || key == 'v')
    {
        for (auto& npc : residents)
        {
            if (npc.job != Vocation::Merchant || npc.body.hp <= 0 || !InTown(player.pos) || !InTown(npc.body.pos)
                || Length(npc.body.pos - player.pos) > 130 || npc.hostility > 0)
            {
                continue;
            }
            if (key == 'b' && player.shards >= 6 && npc.goods > 0 && player.hp < player.maxHp)
            {
                player.shards -= 6;
                npc.wealth = (std::min)(1000000, npc.wealth + 6);
                --npc.goods;
                player.hp = (std::min)(player.maxHp, player.hp + 35);
                Notice(L"상인 거래 / 파편 -6, 회복 +35");
                WorldEvent(L"플레이어 → " + npc.name + L" 회복 구매 / 6파편 이전",
                    IncidentKind::Trade,
                    -1,
                    npc.id,
                    npc.villageId);
                return;
            }
            if (key == 'v' && cargo > 0 && npc.wealth >= 4 && npc.goods < 100)
            {
                --cargo;
                ++npc.goods;
                npc.wealth -= 4;
                player.shards = (std::min)(1000000, player.shards + 4);
                Notice(L"꿈결 1개 판매 / 파편 +4");
                WorldEvent(
                    npc.name + L" → 플레이어 꿈결 판매 / 4파편 이전", IncidentKind::Trade, npc.id, -1, npc.villageId);
                return;
            }
            Notice(L"거래 불가 / 체력·파편·꿈결·상인 재고를 확인하세요.");
            return;
        }
        Notice(L"마을의 상인 가까이에서 B 회복 구매 / V 꿈결 판매");
    }
    if (key == 'g')
    {
        const Vec shrines[] = {{840, 420}, {-240, 420}, {350, 1060}};
        for (int i = 0; i < 3; ++i)
        {
            if (Length(player.pos - shrines[i]) < 95)
            {
                if (!(dreamEvidence & (1 << i)))
                {
                    dreamEvidence |= 1 << i;
                    ++insight;
                    const wchar_t* clues[] = {L"첫 기억: 이 마을의 주민은 꿈이 아니라 선택하는 생명이다.",
                        L"두 번째 기억: 행복을 유지하는 계약에는 떠날 권리가 없었다.",
                        L"세 번째 기억: 전승자는 과거의 주인에게 복종할 의무가 없다."};
                    Notice(clues[i]);
                }
                else
                {
                    Notice(L"이미 읽은 기억입니다. 세 기억을 모아 마을 분수에서 Z/X로 선택하세요.");
                }
                return;
            }
        }
        Notice(L"기억 제단: 동쪽 (840,420), 서쪽 (-240,420), 남쪽 (350,1060). 가까이서 G.");
    }
    if (key == 'z' || key == 'x')
    {
        if (dreamEvidence != 7 || Length(player.pos - Vec{350, 570}) > 120 || dreamEnding != 0)
        {
            Notice(L"세 기억을 모은 뒤 마을 분수 (350,570)에서 Z: 안온한 꿈 유지 / X: 떠날 권리 개방");
            return;
        }
        dreamEnding = key == 'z' ? 1 : 2;
        for (auto& npc : residents)
        {
            npc.raidWeight = dreamEnding == 1 ? npc.raidWeight * .5f : npc.raidWeight;
            npc.insight = (std::min)(1000000, npc.insight + (dreamEnding == 2 ? 3 : 0));
        }
        Notice(dreamEnding == 1 ? L"결말: 유리 안의 아침 / 약탈 성향이 낮아졌지만 꿈의 문은 닫혀 있습니다."
                                : L"결말: 열린 새벽 / 주민 모두 깨달음 +3. 불완전한 자유 속에서 삶이 계속됩니다.");
        WorldEvent(L"꿈 계약 결정 / 결말 " + std::to_wstring(dreamEnding), IncidentKind::Story, -1, 0, 0);
    }
}

int RunDreamWorldTests()
{
    const auto require = [](bool condition, const char* label)
    {
        if (!condition)
        {
            throw std::runtime_error(label);
        }
    };
    try
    {
        Game game(42);
        game.panel = Panel::None;
        game.autoFire = false;
        require(game.residents.size() == 350 && Villages().size() == 7, "seven village population");
        for (const auto& village : Villages())
        {
            const Vec center = VillageCenter(village.id);
            require(game.InTown(center), "village safe area");
            require(std::count_if(game.residents.begin(), game.residents.end(), [&](const Resident& npc)
                { return npc.villageId == village.id; }) == 50, "fifty residents per village");
            for (int y = -1; y <= 1; ++y)
            {
                for (int x = -2; x <= 2; ++x)
                {
                    const auto chunk = GenerateChunk({village.cell.first + x, village.cell.second + y}, 42);
                    require(chunk.enemies[0].hp == 0 && chunk.enemies[1].hp == 0, "whole village has no monster spawn");
                    for (int house = 0; house < 4; ++house)
                    {
                        const int slot = HouseSlot(chunk.cell, house);
                        require(slot >= 0 && slot < HomesPerVillage && !game.Blocked(HomeDoor(village.id, slot, 42)),
                            "every house has a walkable entrance");
                    }
                }
            }
        }
        require(std::abs((24 * ChunkSize - 5 * ChunkSize) / game.MoveSpeed() - 60) < 2
                    && std::abs((22 * ChunkSize - 3 * ChunkSize) / game.MoveSpeed() - 60) < 2,
            "adjacent village edges are about one minute apart");
        for (const auto& npc : game.residents)
        {
            require(!game.Blocked(npc.body.pos), "resident spawns walkable");
            require(!npc.name.empty() && VillageAt(npc.home) == npc.villageId, "named resident home");
            for (const auto& other : game.residents)
            {
                require(npc.id == other.id || npc.name != other.name, "unique resident names");
                require(npc.id == other.id || npc.villageId != other.villageId || npc.homeSlot != other.homeSlot,
                    "each resident owns a different house");
            }
        }
        auto& merchant = game.residents[2];
        game.player.pos = merchant.body.pos;
        game.player.hp = 50;
        game.player.shards = 12;
        const int money = merchant.wealth;
        game.DreamAction('b');
        require(game.player.hp == 85 && game.player.shards == 6 && merchant.wealth == money + 6,
            "purchase transfers wealth and heals");
        game.cargo = 1;
        game.DreamAction('v');
        require(game.cargo == 0 && game.player.shards == 10 && merchant.wealth == money + 2, "sale transfers wealth");
        auto& victim = game.residents[0];
        auto& raider = game.residents[1];
        const int sum = victim.wealth + raider.wealth;
        game.HurtResident(victim, 1000, &raider);
        require(victim.body.hp == 0 && victim.wealth + raider.wealth == sum, "raid wealth conservation");
        const int after = raider.wealth;
        game.HurtResident(victim, 1000, &raider);
        require(raider.wealth == after, "no repeated knockout loot");
        victim.timer = .01f;
        game.UpdateResidents(.02f);
        require(victim.body.hp == victim.maxHp && game.InTown(victim.body.pos), "dream body reforms at home");
        {
            Game combat(3917);
            combat.panel = Panel::None;
            combat.active.clear();
            combat.chunks.clear();
            combat.player.pos = {2145, 420}; // Closer than the NPC after the strike was telegraphed.
            combat.residents.clear();
            Resident target;
            target.id = 1;
            target.body.pos = {2100, 420};
            target.job = Vocation::Merchant;
            target.body.hp = target.maxHp = 100;
            combat.residents.push_back(target);
            Cell cell{3, 0};
            auto chunk = GenerateChunk(cell, combat.seed);
            for (auto& enemy : chunk.enemies)
            {
                enemy.hp = 0;
            }
            Enemy attacker;
            attacker.pos = {2140, 420};
            attacker.hp = 60;
            attacker.windup = .01f;
            attacker.aimResident = 0;
            attacker.aim = target.body.pos;
            chunk.enemies[0] = attacker;
            combat.chunks.emplace(cell, std::move(chunk));
            combat.active.push_back(cell);
            combat.Update(.02f);
            require(combat.residents[0].body.hp == 82, "world monster attacks nearby NPC");
            require(combat.residents[0].hostility == 0, "monster damage is not attributed to the player");
            combat.residents.clear();
            combat.player.pos = VillageCenter(0);
            auto& idleMonster = combat.chunks.at(cell).enemies[0];
            idleMonster.windup = idleMonster.cooldown = 0;
            combat.Update(.02f);
            require(idleMonster.windup == 0, "monster without a valid target does not attack its own position");
        }
        game.DreamAction('p');
        require(game.pkMode && !game.autoFire, "PK requires explicit activation");
        game.player.pos = {840, 420};
        game.DreamAction('g');
        game.DreamAction('g');
        require(game.insight == 1, "evidence collected once");
        game.player.pos = {-240, 420};
        game.DreamAction('g');
        game.player.pos = {350, 1060};
        game.DreamAction('g');
        game.player.pos = {350, 570};
        game.DreamAction('x');
        const int enlightenment = raider.insight;
        game.DreamAction('x');
        require(game.dreamEnding == 2 && raider.insight == enlightenment, "ending effects exactly once");
        const float time = game.societyTime;
        game.panel = Panel::Pause;
        game.Update(.1f);
        require(game.societyTime == time, "explicit pause freezes society");
        game.panel = Panel::None;
        game.player.pos = {6750, 420};
        game.Nearby();
        game.Update(.1f);
        require(game.societyTime > time, "offscreen society updates");
        auto& seeker = game.residents[3];
        seeker.body.pos = {-1500, 455};
        seeker.timer = 0;
        seeker.goods = 0;
        const int wisdom = seeker.insight;
        game.UpdateResidents(.01f);
        require(seeker.insight > wisdom, "seeker meditation");
        const auto file = std::filesystem::temp_directory_path()
                          / (L"project13-dream-test-" + std::to_wstring(GetCurrentProcessId()) + L".txt");
        game.residents.back().wealth = 123;
        require(game.Save(file), "dream save");
        Game loaded;
        {
            Game realm(42);
            realm.StartLetterChapter();
            auto& chief = realm.residents[3];
            chief.insight = 200;
            realm.CouncilSession();
            require(realm.Leader(0) == 3 && realm.councils[0].research == 1 && chief.weapon == 1 &&
                realm.councils[0].vault == 3 * ResidentsPerVillage - 24 - 12, "elected leader spends resident tax");
            auto& raider = realm.residents[1];
            auto& treasury = realm.councils[1];
            treasury.relations[0] = realm.councils[0].relations[1] = -1;
            raider.body.pos = VillageCenter(1);
            const int before = treasury.vault, purse = raider.wealth;
            realm.RaidVault(raider, 1);
            require(raider.wealth > purse && raider.wealth - purse == before - treasury.vault, "raid transfers vault funds");
            treasury.relations[0] = realm.councils[0].relations[1] = 1;
            const int peace = treasury.vault;
            realm.RaidVault(raider, 1);
            require(treasury.vault == peace, "treaty stops vault raid");
            for (int expected : {1, -1})
            {
                const uint32_t roll = CellHash({realm.season + 1, 73}, realm.seed);
                const int from = roll % VillageCount;
                const int to = (from + 1 + (roll / VillageCount) % (VillageCount - 1)) % VillageCount;
                realm.councils[from].relations[to] = realm.councils[to].relations[from] = -expected;
                realm.CouncilSession();
                require(realm.councils[from].relations[to] == expected && realm.councils[to].relations[from] == expected,
                    "negotiated peace and treaty betrayal affect both villages");
            }
            while (realm.season < 24) realm.CouncilSession();
            require(realm.sovereignVillage >= 0 && realm.chapter.stage == LetterChapter::Stage::Letter,
                "world disaster arrives without any quest progress");
            require(realm.Save(file) && loaded.Load(file) && loaded.season == 24 &&
                loaded.sovereignVillage == realm.sovereignVillage && loaded.councils[1].vault == treasury.vault &&
                loaded.residents[3].weapon == chief.weapon, "living world round trip");
            const int afflicted = loaded.sovereignVillage;
            Cell field = Villages()[afflicted].cell;
            field.first += 3;
            auto& sovereign = loaded.chunks.at(field).enemies[1];
            auto hunter = std::find_if(loaded.residents.begin(), loaded.residents.end(), [&](const Resident& r)
                { return r.villageId == afflicted && r.job == Vocation::Hunter && (r.id & 1)
                    && r.id - 1 != loaded.Leader(afflicted); });
            require(hunter != loaded.residents.end(), "calamity has local hunters");
            hunter->body.pos = sovereign.pos;
            hunter->destination = hunter->migrationSlot = -1;
            hunter->goods = 0;
            hunter->victories = 15;
            hunter->timer = 0;
            sovereign.hp = 1;
            loaded.UpdateResidents(.01f);
            require(sovereign.threat == 2 && sovereign.hp == 1, "early inhabitants cannot kill or repel sovereign");
            loaded.season = 36;
            hunter->timer = 0;
            hunter->body.hp = hunter->maxHp;
            loaded.UpdateResidents(.01f);
            require(loaded.sovereignVillage == -1 && sovereign.hp == 0 && sovereign.respawn > 0 &&
                hunter->victories == 15, "veteran repels sovereign without receiving kill credit");
            require(game.Save(file), "restore legacy migration fixture");
        }
        require(loaded.Load(file), "dream load");
        require(loaded.dreamEnding == 2 && loaded.pkMode && loaded.residents[3].insight == seeker.insight,
            "dream state round trip");
        require(loaded.residents.size() == ResidentCount && loaded.residents.back().wealth == 123
                    && loaded.residents.back().name == game.residents.back().name,
            "all seven villages survive save reload");
        std::vector<std::string> savedLines;
        {
            std::ifstream input(file, std::ios::binary);
            std::string line;
            while (std::getline(input, line))
            {
                savedLines.push_back(line);
            }
        }
        const auto writeLegacy = [&](int version)
        {
            std::ofstream output(file, std::ios::binary | std::ios::trunc);
            for (size_t i = 0; i < savedLines.size(); ++i)
            {
                const auto& line = savedLines[i];
                if (i == 0)
                {
                    output << "PROJECT13_SAVE " << version << '\n';
                }
                else if (line.rfind("DREAM_WORLD ", 0) == 0)
                {
                    if (version >= 3)
                    {
                        const int oldCount = version == 3 ? 12 : 72;
                        output << line.substr(0, line.rfind(' ')) << ' ' << oldCount << '\n';
                        for (int row = 0; row < oldCount; ++row)
                        {
                            const auto& npc = game.residents[row];
                            Vec position = npc.body.pos;
                            if (row >= 12)
                            {
                                const Cell oldCells[] = {{0, 0}, {2, 0}, {-2, 0}, {0, 2}, {2, 2}, {-2, 2}};
                                const Cell current = Villages()[npc.villageId].cell, old = oldCells[row / 12];
                                position = position + Vec{(old.first - current.first) * ChunkSize, (old.second - current.second) * ChunkSize};
                            }
                            output << npc.id << ' ' << static_cast<int>(npc.job) << ' ' << static_cast<int>(npc.intent)
                                << ' ' << position.x << ' ' << position.y << ' ' << npc.body.hp << ' ' << npc.maxHp
                                << ' ' << npc.wealth << ' ' << npc.goods << ' ' << npc.insight << ' ' << npc.victories
                                << ' ' << npc.raidWeight << ' ' << npc.timer << ' ' << npc.hostility << '\n';
                        }
                    }
                    output << "END\n";
                    break;
                }
                else
                {
                    output << line << '\n';
                }
            }
            output.close();
            return output.good();
        };
        require(writeLegacy(3) && loaded.Load(file), "legacy v3 migration");
        require(loaded.residents.size() == ResidentCount && loaded.residents[3].insight == seeker.insight
                    && loaded.residents.back().wealth == 20 && loaded.residents.back().insight == 3,
            "legacy resident state preserved and new villages receive ending effects");
        require(writeLegacy(2) && loaded.Load(file) && loaded.residents.size() == ResidentCount, "legacy v2 migration");
        require(writeLegacy(4) && loaded.Load(file) && loaded.residents[71].name == game.residents[71].name
                    && loaded.residents[71].insight == game.residents[71].insight,
            "legacy v4 preserves all 72 resident identities and state");

        Game society(42);
        society.UpdateResidents(.01f);
        require(society.letters.size() == 42 && society.residents[0].news[1].serial == 0,
            "remote news is unknown before letter or traveler arrives");
        society.letters.front().remaining = .01f;
        const int destination = society.letters.front().destination;
        const int source = society.letters.front().news.source;
        auto listener = std::find_if(society.residents.begin(), society.residents.end(), [&](const Resident& npc)
            { return npc.villageId == destination; });
        society.UpdateVillageSociety(.02f);
        require(listener->news[source].serial > 0, "postal arrival delivers actual source news");
        auto& mover = society.residents[0];
        require(!society.StartMigration(mover, 1), "migration requires news about the destination");
        mover.news[1] = listener->news[source];
        mover.news[1].source = 1;
        require(society.StartMigration(mover, 1) && mover.villageId == 0, "migration reserves house before changing membership");
        const int reserved = mover.migrationSlot;
        const auto occupied = std::count_if(society.residents.begin(), society.residents.end(), [&](const Resident& npc)
            { return npc.villageId == 1 && npc.homeSlot == reserved; });
        require(!occupied, "reserved destination house is vacant");
        society.player.pos = {350, 420};
        require(society.Save(file), "save letters and in-progress migration");
        Game restored;
        require(restored.Load(file) && restored.residents[0].destination == 1
                    && restored.residents[0].migrationSlot == reserved && restored.letters.size() == society.letters.size()
                    && restored.residents[0].news[1].serial == mover.news[1].serial,
            "migration, news and postal transit survive reload");
        auto& arrival = restored.residents[0];
        const Vec newHome = HomeDoor(1, reserved, restored.seed);
        for (int step = 0; step < 1000 && Length(arrival.body.pos - newHome) > 8; ++step)
        {
            restored.MoveResident(arrival, newHome, 1.f);
        }
        require(Length(arrival.body.pos - newHome) <= 8, "offscreen resident follows connected roads to destination");
        restored.UpdateResidents(.01f);
        require(arrival.villageId == 1 && arrival.homeSlot == reserved && arrival.destination == -1
                    && Length(arrival.home - HomeDoor(1, reserved, restored.seed)) < .1f,
            "arrival commits new membership and personal home");
        for (int i = 0; i < 300; ++i)
        {
            loaded.WorldEvent(L"test breadcrumb");
        }
        require(loaded.incidents.size() == 256 && loaded.incidents.front().id < loaded.incidents.back().id,
            "bounded monotonic incident history");
        std::error_code error;
        std::filesystem::remove(file, error);
        std::cout << "PASS: dream residents, trade, raid, PK, offscreen update, ending, save/load\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "Dream world check FAILED: " << error.what() << '\n';
        return 1;
    }
}
