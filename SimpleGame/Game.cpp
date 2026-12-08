#include "stdafx.h"
#include "Game.h"
#include <utility>
#include <algorithm>
#include <cctype>

Cell CellAt(Vec p)
{
    return {static_cast<int>(std::floor(p.x / ChunkSize)), static_cast<int>(std::floor(p.y / ChunkSize))};
}

uint32_t CellHash(Cell c, uint32_t seed)
{
    uint32_t h =
        seed ^ (static_cast<uint32_t>(c.first) * 0x9e3779b9u) ^ (static_cast<uint32_t>(c.second) * 0x85ebca6bu);
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    return h ^ (h >> 16);
}

const wchar_t* MoodName(Mood m)
{
    const wchar_t* names[] = {L"고요", L"희망", L"분노", L"두려움", L"경이"};
    return names[static_cast<int>(m)];
}

const wchar_t* RoleName(Role r)
{
    const wchar_t* names[] = {L"방랑자", L"수호자", L"추적자"};
    return names[static_cast<int>(r)];
}

bool IsBossPlaza(Cell cell)
{
    const Cell chapter = CellAt(LetterChapter::Sentinel);
    return cell == CellAt(BossSpawn) || cell == chapter || cell == Cell{chapter.first, chapter.second + 1};
}

std::array<Obstacle, 4> Buildings(Cell c, uint32_t seed)
{
    if (IsBossPlaza(c))
        return {};
    const Vec base{c.first * ChunkSize, c.second * ChunkSize};
    // Buildings stay inside disjoint plots, with a continuous perimeter and cross-street.
    // Even after adding the character's 12-unit collision radius, no plot can seal a road.
    std::array<Obstacle, 4> buildings{};
    for (int i = 0; i < 2; ++i)
    {
        const uint32_t h = CellHash(c, seed + static_cast<uint32_t>(i) * 7919u);
        const float width = 120.f + h % 81;
        const float depth = 90.f + (h >> 8) % 71;
        const float x = (i == 0 ? 165.f : 490.f) + static_cast<float>((h >> 16) % 21) - 10.f;
        const float y = 140.f + (h >> 21) % 51;
        buildings[i] = {base + Vec{x, y}, width, depth, 100.f + (h >> 5) % 121};
    }
    if (c == Cell{0, 0})
    {
        buildings[0] = {base + Vec{190, 190}, 210, 150, 110};
        buildings[1] = {base + Vec{490, 155}, 140, 100, 172};
    }
    if (VillageAt(base + Vec{320, 420}) >= 0)
    {
        // Leave the 420 avenue and the 350 north/south lane continuous through every town.
        buildings[2] = {base + Vec{165, 600}, 150, 40, 86};
        buildings[3] = {base + Vec{490, 600}, 150, 40, 86};
    }
    return buildings;
}

Chunk GenerateChunk(Cell c, uint32_t seed)
{
    Chunk chunk;
    chunk.cell = c;
    chunk.hash = CellHash(c, seed);
    Vec base{c.first * ChunkSize, c.second * ChunkSize};
    const float offset = static_cast<float>(chunk.hash % 41) - 20;
    chunk.enemies[0].pos = base + Vec{360 + offset, 390};
    chunk.enemies[1].pos = base + Vec{490 - offset, 500 + offset};
    if (VillageAt(base + Vec{320, 420}) >= 0)
    {
        for (auto& e : chunk.enemies)
        {
            e.hp = 0;
        }
    }
    return chunk;
}

bool IsPristineChunk(const Chunk& chunk, uint32_t seed)
{
    if (chunk.flags || !chunk.drops.empty()) return false;
    const auto original = GenerateChunk(chunk.cell, seed);
    for (size_t i = 0; i < chunk.enemies.size(); ++i)
    {
        const auto& enemy = chunk.enemies[i];
        const auto& spawn = original.enemies[i];
        if (enemy.rank || enemy.threat || enemy.hp != spawn.hp || enemy.pos.x != spawn.pos.x || enemy.pos.y != spawn.pos.y
            || enemy.respawn || enemy.cooldown || enemy.flash || enemy.windup || enemy.shieldFlash) return false;
    }
    return true;
}

Game::Game(uint32_t worldSeed) : seed(worldSeed)
{
    boss.pos = BossSpawn;
    boss.hp = 0;
    Nearby();
    InitResidents();
    Notice(L"LEVEL 1 / 오른쪽 청록 보급 상자를 E로 열고, 떨어진 아이템에 다가가세요.");
}

void Game::Notice(const std::wstring& text)
{
    message = text;
    messageTime = 6;
    journal.push_back(text);
    if (journal.size() > 40)
    {
        journal.erase(journal.begin());
    }
}

void Game::ClearInput()
{
    keys.fill(false);
}

void Game::Nearby()
{
    const Cell center = CellAt(player.pos);
    if (!chapter.enabled)
        for (const Cell cell : active)
        {
            if (cell == Cell{0,0} || (std::abs(cell.first-center.first) <= 2 && std::abs(cell.second-center.second) <= 2)) continue;
            const auto it = chunks.find(cell);
            if (it != chunks.end() && IsPristineChunk(it->second, seed)) chunks.erase(it);
        }
    active.clear();
    for (int y = -2; y <= 2; ++y)
    {
        for (int x = -2; x <= 2; ++x)
        {
            const Cell c{center.first + x, center.second + y};
            if (chapter.enabled && !LetterChapter::ContainsCell(c.first, c.second))
            {
                continue;
            }
            if (!chunks.count(c))
            {
                Chunk chunk = GenerateChunk(c, seed);
                if (chapter.enabled && c.first == 0 && c.second >= -22 && c.second <= 0)
                {
                    const bool encounter =
                        (c.second == -14 || c.second == LetterChapter::PatrolRow)
                        || (chapter.route == LetterChapter::Route::Shop && (c.second == -4 || c.second == -9));
                    chunk.enemies[0].hp = encounter ? 60 : 0;
                    chunk.enemies[1].hp = encounter && (chunk.hash & 1u) ? 60 : 0;
                }
                chunks.emplace(c, std::move(chunk));
            }
            active.push_back(c);
        }
    }
    // Changed chunks remain available when the player revisits the area.
}

bool Game::Blocked(Vec p) const
{
    // Floating-point precision guard, not a content boundary or an advertised infinite-world guarantee.
    if (std::abs(p.x) > 640000 || std::abs(p.y) > 640000)
    {
        return true;
    }
    const Cell c = CellAt(p);
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            for (const auto& b : Buildings({c.first + x, c.second + y}, seed))
            {
                if (b.w <= 0)
                {
                    continue;
                }
                if (std::abs(p.x - b.center.x) < b.w * .5f + 12 && std::abs(p.y - b.center.y) < b.d * .5f + 12)
                {
                    return true;
                }
            }
        }
    }
    return false;
}

void Game::Move(Vec& pos, Vec delta)
{
    const int steps = (std::max)(1, static_cast<int>(Length(delta) / 6.f) + 1);
    delta = delta * (1.f / steps);
    for (int i = 0; i < steps; ++i)
    {
        Vec next = pos + Vec{delta.x, 0};
        if (!Blocked(next) && (&pos != &player.pos || ChapterAllows(next)))
        {
            pos = next;
        }
        next = pos + Vec{0, delta.y};
        if (!Blocked(next) && (&pos != &player.pos || ChapterAllows(next)))
        {
            pos = next;
        }
    }
}

void Game::Hit(Enemy& e, int damage, bool playerCredit)
{
    for (auto& npc : residents)
    {
        if (&npc.body == &e)
        {
            HurtResident(npc, damage, nullptr, playerCredit);
            return;
        }
    }
    if (e.hp <= 0)
    {
        return;
    }
    if (chapter.enabled && &e == &boss && chapter.recovery <= 0)
    {
        e.shieldFlash = .22f;
        return;
    }
    e.shieldFlash = 0;
    e.hp = (std::max)(e.threat == 2 ? 1 : 0, e.hp - damage);
    e.flash = .15f;
    if (!e.hp)
    {
        if (playerCredit)
            player.kills = (std::min)(1000000, player.kills + 1);
        if (&e == &boss)
        {
            bossAwake = false;
            chapter.stampStep = 0;
            if (chapter.stage == LetterChapter::Stage::Twins)
            {
                chapter.stage = LetterChapter::Stage::Report;
                Notice(L"겹친 소인이 갈라졌어요. 형의 사망 기록과 동생의 서명을 서고에 전하세요.");
                return;
            }
            if (chapter.enabled)
            {
                chapter.stage = LetterChapter::Stage::Delivery;
                Notice(L"문지기가 길을 열었어요. 북쪽 서고에서 E로 편지를 배달하세요.");
                return;
            }
            levelOneComplete = true;
            ++hope;
            player.shards = (std::min)(1000000, player.shards + 8);
            SpawnDrop(e.pos, DropKind::Soul, 60);
            SpawnDrop(e.pos + Vec{24, 0}, DropKind::Weapon, 2);
            panel = Panel::LevelComplete;
            ClearInput();
            Notice(L"LEVEL 1 완료 / 꿈의 문지기 격파 / 희망 +1 · 파편 +8 · 보스 전리품");
            WorldEvent(L"플레이어 꿈의 문지기 격파 / 레벨 1 완료", IncidentKind::Hunt, -1);
            return;
        }
        e.rank = (std::min)(40, e.rank + 1);
        e.threat = 0;
        e.respawn = 18.f;
        if (playerCredit)
        {
            player.shards = (std::min)(1000000, player.shards + 2);
            farmKills = (std::min)(1000000, farmKills + 1);
            fought = true;
            player.mood = Mood::Anger;
            SpawnDrop(e.pos, DropKind::Soul, 15);
            cargo = (std::min)(100, cargo + 1);
            const DropKind bonus = static_cast<DropKind>(1 + (farmKills - 1) % 3);
            SpawnDrop(e.pos + Vec{24, 0}, bonus, bonus == DropKind::Heal ? 30 : 1);
            Notice(L"꿈짐승 격파 / 파편 +2 · 꿈결 +1 / 영혼석과 " + std::wstring(DropName(bonus)) + L" 드랍");
            WorldEvent(L"플레이어 꿈짐승 격파 / 꿈결 +1", IncidentKind::Hunt, -1, 0, VillageAt(player.pos));
        }
    }
}

bool Game::EvadesHit()
{
    if (invulnerable <= 0) return false;
    if (dashCooldown > .85f && chapter.rune != LetterChapter::Rune::None && !chapter.preciseRune)
    {
        chapter.preciseRune = chapter.runeReady = true;
        Notice(chapter.rune == LetterChapter::Rune::Return ? L"정밀 회피 · 다음 잔향탄 관통" : L"정밀 회피 · 다음 갈래탄 광폭 확산");
    }
    return true;
}

void Game::Attack()
{
    if (attackCooldown > 0 || dash > 0)
    {
        return;
    }
    const Enemy* target = AimTarget();
    if (!target || projectiles.size() >= 64)
    {
        return;
    }
    shotDirection = Unit(target->pos - player.pos);
    if (Length(shotDirection) < .01f)
    {
        shotDirection = player.facing;
    }
    attack = .12f;
    attackCooldown = FireInterval();
    projectiles.push_back({player.pos, shotDirection, ShotRange, player.power});
    if (chapter.runeReady)
    {
        if (chapter.rune == LetterChapter::Rune::Return)
        {
            projectiles.back().remaining = ShotRange * 1.5f;
            projectiles.back().pierces = chapter.preciseRune;
        }
        else if (chapter.rune == LetterChapter::Rune::Split && projectiles.size() <= 62)
        {
            const Vec side{-shotDirection.y, shotDirection.x};
            const float spread = chapter.preciseRune ? .32f : .14f;
            for (float offset : {-spread, spread})
            {
                projectiles.push_back({player.pos, Unit(shotDirection + side * offset), ShotRange, player.power / 2});
            }
        }
        else if (chapter.rune == LetterChapter::Rune::Split)
            return; // Keep the charge until both side shots fit.
        chapter.runeReady = chapter.preciseRune = false;
    }
}

void Game::Update(float dt)
{
    residentQueries = residentCandidates = 0;
    if (panel != Panel::None || showSociety)
    {
        return;
    }
    clock += dt;
    UpdateResidents(dt);
    if (panel != Panel::None)
    {
        return;
    }
    messageTime = (std::max)(0.f, messageTime - dt);
    const auto tick = [dt](float& t)
    {
        t = (std::max)(0.f, t - dt);
    };
    tick(attack);
    tick(attackCooldown);
    tick(invulnerable);
    tick(dash);
    tick(dashCooldown);
    tick(magnetTime);
    Vec direction{float(keys['d']) - float(keys['a']), float(keys['s']) - float(keys['w'])};
    if (Length(direction) > 0)
    {
        direction = Unit(direction);
        player.facing = direction;
    }
    if (keys['q'] && dashCooldown <= 0)
    {
        dash = .18f;
        dashCooldown = 1.1f;
        invulnerable = (std::max)(invulnerable, .25f);
        dashDirection = player.facing;
        chapter.runeReady = chapter.rune != LetterChapter::Rune::None;
        ++player.dodges;
    }
    const Vec before = player.pos;
    Move(player.pos, (dash > 0 ? dashDirection * 690.f : direction * MoveSpeed()) * dt);
    player.distance += Length(player.pos - before);
    if (CellAt(before) != CellAt(player.pos))
    {
        Nearby();
    }
    camera = camera + (player.pos - camera) * (1.f - std::exp(-dt * 8.f));
    if (chapter.enabled)
    {
        UpdateChapter(dt);
    }
    if (autoFire || keys[' '])
    {
        Attack();
    }
    UpdateProjectiles(dt);
    if (panel != Panel::None)
    {
        return;
    }
    UpdateBoss(dt);
    if (panel != Panel::None)
    {
        return;
    }

    for (const auto& cell : active)
    {
        auto& enemies = chunks.at(cell).enemies;
        for (size_t index = 0; index < enemies.size(); ++index)
        {
            auto& e = enemies[index];
            if (e.hp <= 0)
            {
                if (!InTown(e.pos) && (!chapter.enabled || e.rank > 0))
                {
                    tick(e.respawn);
                    if (e.respawn > 0) continue;
                    const Enemy spawn = GenerateChunk(cell, seed).enemies[index];
                    if (Length(spawn.pos - player.pos) > ShotRange + 60)
                    {
                        const int rank = e.rank;
                        e = spawn;
                        e.rank = rank;
                        e.hp = e.FieldHealth();
                        e.cooldown = 1.f;
                    }
                }
                continue;
            }
            tick(e.cooldown);
            tick(e.flash);
            Resident* targetNpc = nullptr;
            float npcDistance = 280.f;
            if (e.windup <= 0 && !InTown(e.pos))
            {
                VisitNearbyResidents(e.pos, 280, [&](Resident& npc, int)
                {
                    if (npc.body.hp <= 0 || InTown(npc.body.pos))
                    {
                        return;
                    }
                    const float distance = Length(npc.body.pos - e.pos);
                    if ((distance < npcDistance || (targetNpc && distance == npcDistance && npc.id < targetNpc->id))
                        && ClearPath(e.pos, npc.body.pos, 4))
                    {
                        targetNpc = &npc;
                        npcDistance = distance;
                    }
                });
            }
            const bool targetPlayer = !InTown(player.pos) && (!targetNpc
                || Length(player.pos - e.pos) <= npcDistance);
            const Vec targetPos = targetPlayer ? player.pos : targetNpc ? targetNpc->body.pos : e.pos;
            const Vec delta = targetPos - e.pos;
            const float distance = Length(delta);
            if (e.windup > 0)
            {
                e.windup -= dt;
                if (e.windup <= 0)
                {
                    e.cooldown = 1.15f;
                    if (e.aimResident < 0 && !InTown(player.pos) && Length(player.pos - e.aim) < 76 && !EvadesHit())
                    {
                        player.hp -= e.FieldDamage();
                        invulnerable = .55f;
                        player.mood = player.hp <= 35 ? Mood::Fear : Mood::Anger;
                        if (player.hp <= 0)
                        {
                            player.hp = 0;
                            Die(LetterChapter::Cause::Beast);
                            return;
                        }
                    }
                    else if (e.aimResident >= 0 && static_cast<size_t>(e.aimResident) < residents.size())
                    {
                        auto& locked = residents[e.aimResident];
                        if (locked.body.hp > 0 && !InTown(locked.body.pos) && Length(locked.body.pos - e.aim) < 76)
                            HurtResident(locked, e.FieldDamage());
                    }
                }
            }
            else if ((targetPlayer || targetNpc) && distance < 280)
            {
                if (distance > 67)
                {
                    Move(e.pos, Unit(delta) * (85.f * dt));
                }
                else if (e.cooldown <= 0)
                {
                    e.windup = .65f;
                    e.aimResident = targetPlayer ? -1 : static_cast<int>(targetNpc - residents.data());
                    e.aim = targetPos;
                }
            }
        }
    }
    for (auto& echo : echoes)
    {
        if (chapter.enabled)
        {
            break; // Archive echoes are witnesses, not persistent combat power.
        }
        if (Length(echo.pos - player.pos) > 1200)
        {
            continue;
        }
        tick(echo.cooldown);
        echo.phase += dt;
        if (echo.role == Role::Hunter)
        {
            Enemy* target = nullptr;
            float nearest = 300;
            for (const auto& cell : active)
            {
                for (auto& e : chunks.at(cell).enemies)
                {
                    if (e.hp > 0 && Length(e.pos - echo.pos) < nearest && ClearPath(echo.pos, e.pos, 4))
                    {
                        nearest = Length(e.pos - echo.pos);
                        target = &e;
                    }
                }
            }
            if (target)
            {
                if (nearest > 65)
                {
                    Move(echo.pos, Unit(target->pos - echo.pos) * (120.f * dt));
                }
                else if (echo.cooldown <= 0)
                {
                    // NPC attacks do not invent player actions or award player kill credit.
                    Hit(*target, 16, false);
                    echo.cooldown = .8f;
                }
                continue;
            }
        }
        if (echo.role == Role::Guardian && Length(echo.pos - player.pos) < 350)
        {
            const float distance = Length(echo.pos - player.pos);
            if (distance > 72)
            {
                Move(echo.pos, Unit(player.pos - echo.pos) * (105.f * dt));
            }
            else if (echo.cooldown <= 0 && player.hp < player.maxHp)
            {
                player.hp = (std::min)(player.maxHp, player.hp + 8);
                echo.cooldown = 4;
            }
        }
        else
        {
            const float radius = echo.role == Role::Wanderer ? 95.f : 42.f;
            const Vec target =
                echo.origin + Vec{std::sin(echo.phase * .6f) * radius, std::cos(echo.phase * .6f) * 45.f};
            const Vec travel = target - echo.pos;
            Move(echo.pos, Unit(travel) * (std::min)(Length(travel), dt * (echo.memory.dodges > 2 ? 120.f : 65.f)));
        }
    }
    UpdateDrops(dt);
    CheckLevelOne();
}

Game::Target Game::Nearest() const
{
    Target target;
    const auto offer = [&](int kind, Vec p, Cell cell, int index = 0)
    {
        const float distance = Length(player.pos - p);
        if (distance < target.distance)
        {
            target = {kind, index, cell, distance};
        }
    };
    if (!chapter.enabled)
    {
        offer(1, {550, 340}, {0, 0});
        offer(2, {135, 420}, {0, 0});
    }
    for (const auto& cell : active)
    {
        const auto& c = chunks.at(cell);
        Vec base{cell.first * ChunkSize, cell.second * ChunkSize};
        if (!(c.flags & 1))
        {
            offer(3, base + Vec{430, 420}, cell);
        }
        if (!(c.flags & 2))
        {
            offer(4, base + Vec{180, 550}, cell);
        }
        if (!chapter.enabled && dream && !secretFound && cell == Cell{0, 0})
        {
            offer(5, {575, 540}, cell);
        }
    }
    for (size_t i = chapter.enabled && !echoes.empty() ? echoes.size() - 1 : 0; i < echoes.size(); ++i)
    {
        offer(6, echoes[i].pos, {}, static_cast<int>(i));
    }
    return target;
}

std::wstring Game::Prompt() const
{
    if (chapter.enabled)
    {
        const auto prompt = ChapterPrompt();
        if (!prompt.empty())
        {
            return prompt;
        }
    }
    switch (Nearest().kind)
    {
    case 1:
        return L"E  등가교환 단말";
    case 2:
        return std::wstring(L"E  ") + StoryCitizenName + (rescued ? L"와 이야기" : L" 구조 / 파편 2개");
    case 3:
    case 4:
        return L"E  보급 상자 열기";
    case 5:
        return L"E  존재하지 않는 열세 번째 기록";
    case 6:
        return L"E  전승 NPC와 대화";
    default:
        return L"사거리 320 자동 조준 / R 자동 발사 전환 / 드랍에 다가가 습득";
    }
}

void Game::Interact()
{
    if (chapter.enabled && ChapterInteract())
    {
        return;
    }
    Target target = Nearest();
    switch (target.kind)
    {
    case 1:
        panel = Panel::Trade;
        break;
    case 2:
        panel = Panel::Citizen;
        break;
    case 3:
    case 4:
        chunks.at(target.cell).flags |= target.kind == 3 ? 1u : 2u;
        player.shards += 2;
        player.mood = Mood::Wonder;
        {
            const Vec position{target.cell.first * ChunkSize + (target.kind == 3 ? 430.f : 180.f),
                target.cell.second * ChunkSize + (target.kind == 3 ? 420.f : 550.f)};
            SpawnDrop(position, DropKind::Soul, 12);
            if (chapter.enabled && chapter.stage == LetterChapter::Stage::Road
                && target.cell == Cell{0, LetterChapter::SupplyRow} && target.kind == 4)
                SpawnDrop(position, DropKind::Heal, 30);
            if (target.cell == Cell{0, 0} && target.kind == 3)
            {
                SpawnDrop(position + Vec{35, 0}, DropKind::Weapon, 1);
                SpawnDrop(position + Vec{0, 40}, DropKind::Heal, 30);
                SpawnDrop(position + Vec{65, 35}, DropKind::Magnet, 1);
            }
        }
        Notice(L"보급 개봉 / 파편 +2 / 떨어진 아이템에 다가가세요. 같은 상자는 한 번만 열립니다.");
        break;
    case 5:
        secretFound = true;
        player.shards += 5;
        player.mood = Mood::Wonder;
        ++hope;
        Notice(L"XIII 발견: 도시의 장부에 없는 이름. 파편 +5 / 희망 +1 / 금빛 유산 표식 해금");
        break;
    case 6:
        selectedEcho = target.index;
        panel = Panel::Echo;
        echoes[selectedEcho].met = true;
        ++echoes[selectedEcho].talks;
        Notice(EchoDialogue(echoes[selectedEcho]));
        break;
    default:
        Notice(L"가까운 대상에게 다가가 E를 누르세요.");
        break;
    }
    if (panel != Panel::None)
    {
        ClearInput();
    }
}

void Game::RequestLoad()
{
    if (panel != Panel::ConfirmLoad)
    {
        beforeLoad = panel;
    }
    panel = Panel::ConfirmLoad;
    slotStatus.clear();
    ClearInput();
}

void Game::RequestSave()
{
    slotStatus = Save(savePath) ? L"저장 완료" : L"저장 실패 · 경로와 디스크 공간을 확인하세요.";
    message = slotStatus;
    messageTime = 6;
}

std::wstring Game::EchoDialogue(const Echo& e) const
{
    if (chapter.enabled)
    {
        const Cell where = CellAt(e.memory.pos);
        return std::wstring(L"난 ") + LetterChapter::RouteName(e.route) + L" 길을 택했어. 구역 "
            + std::to_wstring(where.second) + L"에서 " + LetterChapter::CauseName(e.cause)
            + L". 자세한 기록은 TAB을 눌러 읽어 봐.";
    }
    // Offline fallback: variation uses only verified life data, never changes game state.
    const std::wstring opening = e.talks % 2 ? L"네 걸음이 낯설지 않아. " : L"이 골목을 전에 걸었던 것 같아. ";
    std::wstring memory;
    if (e.role == Role::Guardian)
    {
        memory = L"누군가를 도왔던 손의 온기가 남아 있어. 이번에는 내가 널 지킬게.";
    }
    else if (e.role == Role::Hunter)
    {
        memory = L"공격을 피하고 맞받아치던 몸이 기억나. 꿈짐승은 내가 맡을게.";
    }
    else
    {
        memory = L"아직 가보지 못한 길이 마음에 걸려. 이 골목의 끝을 함께 찾아보자.";
    }
    return opening + memory + L" 마지막 감정은 '" + MoodName(e.memory.mood) + L"'이었어.";
}

void Game::Die(LetterChapter::Cause cause)
{
    WorldEvent(L"삶 " + std::to_wstring(player.id) + L" 사망 / 전승 NPC 생성",
        IncidentKind::Death,
        -1,
        player.id,
        VillageAt(player.pos));
    Echo e;
    e.memory = player;
    e.memory.hp = 0;
    e.pos = player.pos;
    e.origin = player.pos;
    e.role = player.helped > 0 ? Role::Guardian : player.hits >= 3 ? Role::Hunter : Role::Wanderer;
    e.cause = cause;
    if (chapter.enabled)
    {
        e.rune = chapter.rune;
        e.route = chapter.route;
        // Keep the actual death location in memory; only the newest witness appears at the inn.
        e.pos = e.origin = {350, 420};
        if (echoes.size() >= LetterChapter::ArchiveLimit)
        {
            echoes.erase(echoes.begin());
        }
        echoes.push_back(e);
        ++player.id;
        RestartLetterChapter();
        selectedEcho = static_cast<int>(echoes.size()) - 1;
        archivePage = selectedEcho / 4;
        panel = Panel::Death;
        return;
    }
    if (echoes.size() >= LetterChapter::ArchiveLimit) echoes.erase(echoes.begin());
    echoes.push_back(e);
    Life next;
    next.id = player.id + 1;
    player = next;
    cargo = 0;
    pkMode = false;
    camera = player.pos;
    dream = false;
    projectiles.clear();
    magnetTime = 0;
    if (bossAwake)
    {
        boss.hp = BossMaxHp;
        boss.windup = 0;
        boss.cooldown = 2;
    }
    attack = attackCooldown = dash = dashCooldown = 0;
    invulnerable = 2;
    selectedEcho = static_cast<int>(echoes.size()) - 1;
    panel = Panel::Death;
    ClearInput();
    Nearby();
    Notice(L"삶 " + std::to_wstring(e.memory.id) + L" 전승 완료 / " + RoleName(e.role) + L" / 마지막 감정: "
           + MoodName(e.memory.mood));
}

void Game::Choose(int choice)
{
    if (ChooseChapter(choice))
    {
        return;
    }
    if (panel == Panel::Trade)
    {
        if (choice == 1)
        {
            if (player.trades >= 3)
            {
                Notice(L"이번 삶의 강화 교환은 최대 세 번입니다.");
                return;
            }
            ++player.trades;
            RefreshStats();
            exchanged = true;
            player.mood = Mood::Fear;
            Notice(L"교환 확정 / 이번 삶의 최대 체력 -20 / 공격력 +9");
        }
        else if (choice == 2)
        {
            if (player.shards < 3 || player.hp == player.maxHp)
            {
                Notice(L"회복에는 파편 3개와 손상된 체력이 필요합니다.");
                return;
            }
            player.shards -= 3;
            player.hp = (std::min)(player.maxHp, player.hp + 45);
            player.mood = Mood::Hope;
            Notice(L"파편 -3 / 체력 +45 (상한 이내)");
        }
    }
    else if (panel == Panel::Citizen && choice == 1)
    {
        if (player.helped > 0)
        {
            Notice(L"이번 삶에서 이미 도움을 건넸습니다. 고마워.");
            return;
        }
        if (player.shards < 2)
        {
            Notice(L"청록색 상자에서 기억 파편 2개를 구해주세요.");
            return;
        }
        player.shards -= 2;
        ++player.helped;
        player.mood = Mood::Hope;
        if (!rescued)
        {
            hope += 2;
            rescued = true;
            Notice(L"시민 구조 / 파편 -2 / 희망 +2 / 대피소 조명이 켜졌습니다.");
        }
        else
        {
            Notice(L"대피소 보급 / 파편 -2 / 이번 삶의 도움과 희망이 기억됩니다.");
        }
    }
    else if (panel == Panel::Citizen && choice == 2)
    {
        Notice(
            std::wstring(StoryCitizenName) + L": 단말 남동쪽의 빈 표식, T로 꿈에 들어가면 열세 번째 기록이 보일 거야.");
    }
    panel = Panel::None;
    ClearInput();
}

void Game::Press(unsigned char input)
{
    const unsigned char key = static_cast<unsigned char>(std::tolower(input));
    const bool repeat = keys[key];
    keys[key] = true;
    if (repeat)
    {
        return;
    }
    if (key == 27)
    {
        if (panel == Panel::ConfirmLoad)
        {
            panel = beforeLoad;
            slotStatus = message = L"불러오기를 취소했어요.";
            messageTime = 6;
            ClearInput();
            return;
        }
        if (panel == Panel::Archive)
        {
            panel = beforeArchive;
            ClearInput();
            return;
        }
        if (chapter.enabled && (panel == Panel::Briefing || panel == Panel::Death || panel == Panel::LevelComplete))
        {
            return;
        }
        slotStatus.clear();
        panel = panel == Panel::None ? Panel::Pause : Panel::None;
        ClearInput();
        return;
    }
    if (key == '\t')
    {
        if (panel == Panel::ConfirmLoad || panel == Panel::ConfirmDeath ||
            (chapter.enabled && panel != Panel::None && panel != Panel::Archive && panel != Panel::Pause))
        {
            return;
        }
        if (panel == Panel::Archive)
            panel = beforeArchive;
        else
        {
            beforeArchive = panel;
            panel = Panel::Archive;
        }
        ClearInput();
        return;
    }
    if (panel == Panel::Archive)
    {
        if (chapter.enabled && key == 'm' && selectedEcho >= 0 && selectedEcho < static_cast<int>(echoes.size()))
        {
            const Vec at = echoes[selectedEcho].memory.pos;
            if (deathWaypoint && deathWaypoint->x == at.x && deathWaypoint->y == at.y)
                deathWaypoint.reset();
            else deathWaypoint = at;
            return;
        }
        if (chapter.enabled && key >= '1'  && key <= '4')
        {
            const int index = archivePage * 4 + key - '1';
            if (index < static_cast<int>(echoes.size()))
            {
                selectedEcho = index;
                if (echoes[index].route != LetterChapter::Route::None)
                {
                    chapter.postboxClue = true;
                }
            }
        }
        if (key == 'a')
        {
            archivePage = (std::max)(0, archivePage - 1);
        }
        if (key == 'd')
        {
            archivePage = (std::min)((std::max)(0, (static_cast<int>(echoes.size()) - 1) / 4), archivePage + 1);
        }
        if (key == 'w')
        {
            if (chapter.enabled)
            {
                selectedEcho = -1;
            }
            journalPage = (std::max)(0, journalPage - 1);
        }
        if (key == 's')
        {
            if (chapter.enabled)
            {
                selectedEcho = -1;
            }
            journalPage = (std::min)((std::max)(0, static_cast<int>(journal.size()) - 1), journalPage + 1);
        }
        return;
    }
    if (panel == Panel::ConfirmDeath && key == 13)
    {
        Die(LetterChapter::Cause::Abandoned);
        return;
    }
    if (panel == Panel::ConfirmLoad && key == 13)
    {
        std::error_code error;
        if (!std::filesystem::exists(savePath, error) && !error)
        {
            panel = beforeLoad;
            slotStatus = L"저장 파일이 없어요.";
        }
        else if (!Load(savePath))
        {
            panel = beforeLoad;
            slotStatus = L"저장 파일을 읽지 못했어요. 파일 손상 또는 접근 권한을 확인하세요.";
        }
        else
            slotStatus = L"불러오기 완료";
        message = slotStatus;
        messageTime = 6;
        ClearInput();
        return;
    }
    if (chapter.enabled && key == 13 && (panel == Panel::Death || panel == Panel::LevelComplete))
    {
        if (panel == Panel::LevelComplete && chapter.stage == LetterChapter::Stage::Complete)
        {
            chapter.stage = LetterChapter::Stage::Replies;
            panel = Panel::None;
            Notice(ReplyPostmarks() + L". 02:40 봉투에는 보급권, 03:10 봉투에는 새 주소가 있어요.");
            if (chapter.hiddenMail) Notice(std::wstring(L"금빛 인장이 새 주소의 소인을 읽었어요: ") + Villages()[ReplyVillage()].name);
            ClearInput();
            return;
        }
        if (panel == Panel::LevelComplete)
        {
            RestartLetterChapter();
        }
        panel = Panel::Briefing;
        ClearInput();
        return;
    }
    if (panel == Panel::Ledger)
    {
        if (key == '1' || key == '2') ChooseChapter(key - '0');
        return;
    }
    if (panel == Panel::Letter || panel == Panel::LetterShop || panel == Panel::LetterSignal)
    {
        if (key == '1' || key == 13)
        {
            Choose(1);
        }
        return;
    }
    if (panel == Panel::Briefing || panel == Panel::Death || panel == Panel::Pause || panel == Panel::LevelComplete)
    {
        if (key == 13)
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }
    if (panel == Panel::Echo)
    {
        if (key == 13 || key == 'e')
        {
            panel = Panel::None;
            ClearInput();
        }
        return;
    }
    if (panel == Panel::Trade || panel == Panel::Citizen)
    {
        if (key >= '1' && key <= '3')
        {
            Choose(key - '0');
        }
        return;
    }
    if (panel != Panel::None)
    {
        return;
    }
    if (key == 'e')
    {
        Interact();
    }
    if (key == 'n')
    {
        showSociety = !showSociety;
    }
    if (showSociety && (key == '[' || key == ']'))
    {
        societyPage = std::clamp(societyPage + (key == ']' ? 1 : -1), 0, 4);
    }
    if (key == 'i'
        || (!chapter.enabled && (key == 'p' || key == 'b' || key == 'v' || key == 'g' || key == 'z' || key == 'x')))
    {
        DreamAction(key);
    }
    if (key == 'r')
    {
        autoFire = !autoFire;
        Notice(autoFire ? L"자동 발사 ON / 사거리 안의 보이는 적을 자동 조준"
                        : L"자동 발사 OFF / SPACE를 누르는 동안 자동 조준 사격");
    }
    if (key == 't' && !chapter.enabled)
    {
        dream = !dream;
        player.mood = Mood::Wonder;
        Notice(dream ? L"꿈의 이면 / 숨겨진 XIII 표식과 기억을 찾아보세요."
                     : L"꿈의 표면 / 몽유 마을로 돌아왔습니다. 현실은 아직 멀리 있습니다.");
    }
    if (key == 'k')
    {
        panel = Panel::ConfirmDeath;
        ClearInput();
    }
}

void Game::Release(unsigned char key)
{
    keys[static_cast<unsigned char>(std::tolower(key))] = false;
}

std::wstring Game::Objective() const
{
    if (!levelOneComplete)
    {
        if (bossAwake)
        {
            return L"동쪽 대로의 꿈의 문지기 처치 · 구역 (" + std::to_wstring(CellAt(BossSpawn).first)
                + L"," + std::to_wstring(CellAt(BossSpawn).second) + L")";
        }
        if (!(chunks.at({0, 0}).flags & 1) && learnedDrops == 0)
        {
            return L"LEVEL 1 / 오른쪽 청록 상자에서 E / 드랍 수집을 익혀보세요";
        }
        return L"LEVEL 1 / 꿈짐승 " + std::to_wstring((std::min)(6, farmKills)) + L"/6 · Lv."
               + std::to_wstring(player.level) + L"/3 · 4종 수집 → 보스";
    }
    if (!rescued)
    {
        return L"01  기억 파편을 모아 대피소 시민을 도우세요.";
    }
    if (!exchanged)
    {
        return L"02  등가교환 단말에서 체력과 힘을 교환하세요.";
    }
    if (!fought)
    {
        return L"03  마을 바깥으로 나가 꿈짐승을 격파하세요.";
    }
    if (echoes.empty())
    {
        return L"04  한 삶을 마치면 전승 기록이 남아요.";
    }
    if (std::none_of(echoes.begin(),
            echoes.end(),
            [](const Echo& e)
            {
                return e.met;
            }))
    {
        return L"05  지도에 표시된 전승 NPC를 찾아 E로 대화하세요.";
    }
    return L"검증 완료  /  다른 행동으로 다음 삶을 살아보세요. XIII도 찾아보세요.";
}
