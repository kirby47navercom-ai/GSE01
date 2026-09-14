#include "stdafx.h"
#include "Game.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <windows.h>

float Length(Vec v)
{
    return std::sqrt(v.x * v.x + v.y * v.y);
}

Vec Unit(Vec v)
{
    const float len = Length(v);
    return len > .001f ? v * (1.f / len) : Vec{};
}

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

std::array<Obstacle, 2> Buildings(Cell c, uint32_t seed)
{
    const Vec base{c.first * ChunkSize, c.second * ChunkSize};
    if (c == Cell{0, 0})
    {
        return {{{base + Vec{190, 190}, 210, 150, 110}, {base + Vec{490, 155}, 140, 100, 172}}};
    }
    // Buildings stay inside disjoint plots, with a continuous perimeter and cross-street.
    // Even after adding the character's 12-unit collision radius, no plot can seal a road.
    std::array<Obstacle, 2> buildings;
    for (int i = 0; i < 2; ++i)
    {
        const uint32_t h = CellHash(c, seed + static_cast<uint32_t>(i) * 7919u);
        const float width = 120.f + h % 81;
        const float depth = 90.f + (h >> 8) % 71;
        const float x = (i == 0 ? 165.f : 490.f) + static_cast<float>((h >> 16) % 21) - 10.f;
        const float y = 140.f + (h >> 21) % 51;
        buildings[i] = {base + Vec{x, y}, width, depth, 100.f + (h >> 5) % 121};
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
    if (c == Cell{0, 0})
    {
        for (auto& e : chunk.enemies)
        {
            e.hp = 0;
        }
    }
    return chunk;
}

Game::Game(uint32_t worldSeed) : seed(worldSeed)
{
    boss.pos = BossSpawn;
    boss.hp = 0;
    Nearby();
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
    active.clear();
    for (int y = -2; y <= 2; ++y)
    {
        for (int x = -2; x <= 2; ++x)
        {
            const Cell c{center.first + x, center.second + y};
            if (!chunks.count(c))
            {
                chunks.emplace(c, GenerateChunk(c, seed));
            }
            active.push_back(c);
        }
    }
    // ponytail: retain visited chunk deltas in memory; disk paging is needed for long campaigns.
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
        if (!Blocked(next))
        {
            pos = next;
        }
        next = pos + Vec{0, delta.y};
        if (!Blocked(next))
        {
            pos = next;
        }
    }
}

void Game::Hit(Enemy& e, int damage, bool playerCredit)
{
    if (e.hp <= 0)
    {
        return;
    }
    e.hp = (std::max)(0, e.hp - damage);
    e.flash = .15f;
    if (!e.hp)
    {
        if (&e == &boss)
        {
            bossAwake = false;
            levelOneComplete = true;
            ++hope;
            player.shards = (std::min)(1000000, player.shards + 8);
            SpawnDrop(e.pos, DropKind::Soul, 60);
            SpawnDrop(e.pos + Vec{24, 0}, DropKind::Weapon, 2);
            panel = Panel::LevelComplete;
            ClearInput();
            Notice(L"LEVEL 1 완료 / 폐기장 감시자 격파 / 희망 +1 · 파편 +8 · 보스 전리품");
            return;
        }
        e.respawn = 18.f;
        if (playerCredit)
        {
            player.shards = (std::min)(1000000, player.shards + 2);
            player.kills = (std::min)(1000000, player.kills + 1);
            farmKills = (std::min)(1000000, farmKills + 1);
            fought = true;
            player.mood = Mood::Anger;
            SpawnDrop(e.pos, DropKind::Soul, 15);
            const DropKind bonus = static_cast<DropKind>(1 + (farmKills - 1) % 3);
            SpawnDrop(e.pos + Vec{24, 0}, bonus, bonus == DropKind::Heal ? 30 : 1);
            Notice(L"드론 격파 / 파편 +2 / 영혼석과 " + std::wstring(DropName(bonus)) + L" 드랍");
        }
    }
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
}

void Game::Update(float dt)
{
    if (panel != Panel::None)
    {
        return;
    }
    clock += dt;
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
                if (cell != Cell{0, 0})
                {
                    tick(e.respawn);
                    const Enemy spawn = GenerateChunk(cell, seed).enemies[index];
                    if (e.respawn <= 0 && Length(spawn.pos - player.pos) > ShotRange + 60)
                    {
                        e = spawn;
                        e.cooldown = 1.f;
                    }
                }
                continue;
            }
            tick(e.cooldown);
            tick(e.flash);
            const Vec delta = player.pos - e.pos;
            const float distance = Length(delta);
            if (e.windup > 0)
            {
                e.windup -= dt;
                if (e.windup <= 0)
                {
                    e.cooldown = 1.15f;
                    if (Length(player.pos - e.aim) < 76 && invulnerable <= 0)
                    {
                        player.hp -= 18;
                        invulnerable = .55f;
                        player.mood = player.hp <= 35 ? Mood::Fear : Mood::Anger;
                        if (player.hp <= 0)
                        {
                            player.hp = 0;
                            Die();
                            return;
                        }
                    }
                }
            }
            else if (distance < 280 && CellAt(player.pos) != Cell{0, 0})
            {
                if (distance > 67)
                {
                    Move(e.pos, Unit(delta) * (85.f * dt));
                }
                else if (e.cooldown <= 0)
                {
                    e.windup = .65f;
                    e.aim = player.pos;
                }
            }
        }
    }
    for (auto& echo : echoes)
    {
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
    offer(1, {550, 340}, {0, 0});
    offer(2, {135, 420}, {0, 0});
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
        if (dream && !secretFound && cell == Cell{0, 0})
        {
            offer(5, {575, 540}, cell);
        }
    }
    for (size_t i = 0; i < echoes.size(); ++i)
    {
        offer(6, echoes[i].pos, {}, static_cast<int>(i));
    }
    return target;
}

std::wstring Game::Prompt() const
{
    switch (Nearest().kind)
    {
    case 1:
        return L"E  등가교환 단말";
    case 2:
        return rescued ? L"E  시민과 이야기" : L"E  시민 구조 / 파편 2개";
    case 3:
    case 4:
        return L"E  보급 상자 열기 / 드랍에 다가가 자동 습득";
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

std::wstring Game::EchoDialogue(const Echo& e) const
{
    // Offline fallback: variation uses only verified life data, never changes game state.
    const std::wstring opening = e.talks % 2 ? L"네 걸음이 낯설지 않아. " : L"이 골목을 전에 걸었던 것 같아. ";
    std::wstring memory;
    if (e.role == Role::Guardian)
    {
        memory = L"누군가를 도왔던 손의 온기가 남아 있어. 이번에는 내가 널 지킬게.";
    }
    else if (e.role == Role::Hunter)
    {
        memory = L"공격을 피하고 맞받아치던 몸이 기억나. 드론은 내가 맡을게.";
    }
    else
    {
        memory = L"아직 가보지 못한 길이 마음에 걸려. 이 골목의 끝을 함께 찾아보자.";
    }
    return opening + memory + L" 마지막 감정은 '" + MoodName(e.memory.mood) + L"'이었어.";
}

void Game::Die()
{
    Echo e;
    e.memory = player;
    e.memory.hp = 0;
    e.pos = player.pos;
    e.origin = player.pos;
    e.role = player.helped > 0 ? Role::Guardian : player.hits >= 3 ? Role::Hunter : Role::Wanderer;
    echoes.push_back(e);
    Life next;
    next.id = player.id + 1;
    player = next;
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
        Notice(L"시민: 단말 남동쪽의 빈 표식, T로 꿈에 들어가면 열세 번째 기록이 보일 거야.");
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
        panel = panel == Panel::None ? Panel::Pause : Panel::None;
        ClearInput();
        return;
    }
    if (key == '\t')
    {
        panel = panel == Panel::Archive ? Panel::None : Panel::Archive;
        ClearInput();
        return;
    }
    if (panel == Panel::Archive)
    {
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
            journalPage = (std::max)(0, journalPage - 1);
        }
        if (key == 's')
        {
            journalPage = (std::min)((std::max)(0, static_cast<int>(journal.size()) - 1), journalPage + 1);
        }
        return;
    }
    if (panel == Panel::ConfirmDeath && key == 13)
    {
        Die();
        return;
    }
    if (panel == Panel::ConfirmLoad && key == 13)
    {
        const bool ok = Load(savePath);
        if (!ok)
        {
            panel = Panel::None;
            Notice(L"저장을 읽지 못했습니다. 현재 세계는 유지됩니다.");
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
    if (key == 'r')
    {
        autoFire = !autoFire;
        Notice(autoFire ? L"자동 발사 ON / 사거리 안의 보이는 적을 자동 조준"
                        : L"자동 발사 OFF / SPACE를 누르는 동안 자동 조준 사격");
    }
    if (key == 't')
    {
        dream = !dream;
        player.mood = Mood::Wonder;
        Notice(dream ? L"꿈 접속 / 전투 위험은 계속됩니다. 숨겨진 XIII 표식을 찾아보세요."
                     : L"현실 복귀 / 발견한 기억은 남습니다.");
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
            return L"LEVEL 1 / 동쪽 (1,0) 폐기장 감시자 처치 / 붉은 원 밖으로 회피";
        }
        if (!(chunks.at({0, 0}).flags & 1) && learnedDrops == 0)
        {
            return L"LEVEL 1 / 오른쪽 청록 상자에서 E / 드랍 수집을 익혀보세요";
        }
        return L"LEVEL 1 / 드론 " + std::to_wstring((std::min)(6, farmKills)) + L"/6 · Lv."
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
        return L"03  대피소 바깥으로 나가 감시 드론을 격파하세요.";
    }
    if (echoes.empty())
    {
        return L"04  한 삶을 마치세요. 전투 사망 또는 K 테스트 사망.";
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

namespace
{
    std::string Utf8(const std::wstring& text)
    {
        if (text.empty())
        {
            return {};
        }
        const int size =
            WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
        std::string out(size, '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
        return out;
    }

    std::wstring Wide(const std::string& text)
    {
        if (text.empty())
        {
            return {};
        }
        const int size =
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
        if (size <= 0)
        {
            throw std::runtime_error("Invalid UTF-8");
        }
        std::wstring out(size, L'\0');
        MultiByteToWideChar(
            CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), out.data(), size);
        return out;
    }

    bool ValidVec(Vec v)
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::abs(v.x) <= 642000 && std::abs(v.y) <= 642000;
    }

    void WriteLife(std::ostream& out, const Life& p)
    {
        out << p.pos.x << ' ' << p.pos.y << ' ' << p.facing.x << ' ' << p.facing.y << ' ' << p.id << ' ' << p.hp << ' '
            << p.maxHp << ' ' << p.power << ' ' << p.shards << ' ' << p.hits << ' ' << p.dodges << ' ' << p.helped
            << ' ' << p.trades << ' ' << p.distance << ' ' << static_cast<int>(p.mood) << ' ' << p.level << ' '
            << p.experience << ' ' << p.weaponRank << ' ' << p.kills << '\n';
    }

    bool ReadLife(std::istream& in, Life& p)
    {
        int mood = 0;
        if (!(in >> p.pos.x >> p.pos.y >> p.facing.x >> p.facing.y >> p.id >> p.hp >> p.maxHp >> p.power >> p.shards
                >> p.hits >> p.dodges >> p.helped >> p.trades >> p.distance >> mood >> p.level >> p.experience
                >> p.weaponRank >> p.kills))
        {
            return false;
        }
        if (!ValidVec(p.pos) || !ValidVec(p.facing) || p.id < 1 || p.id > 4097 || p.hp < 0 || p.hp > p.maxHp
            || p.maxHp < 40 || p.maxHp > 290 || p.power < 24 || p.power > 148 || p.shards < 0 || p.shards > 1000000
            || Length(p.facing) > .999f + 0.01f || p.hits < 0 || p.hits > 1000000 || p.dodges < 0 || p.dodges > 1000000
            || p.helped < 0 || p.helped > 1 || p.trades < 0 || p.trades > 3 || !std::isfinite(p.distance)
            || p.distance < 0 || p.distance > 1.e9f || mood < 0 || mood > 4 || p.level < 1 || p.level > MaxLifeLevel
            || p.experience < 0 || p.experience >= ExperienceForLevel(p.level)
            || (p.level == MaxLifeLevel && p.experience != 0) || p.weaponRank < 0 || p.weaponRank > 10 || p.kills < 0
            || p.kills > 1000000)
        {
            return false;
        }
        if (p.maxHp != 100 + (p.level - 1) * 10 - p.trades * 20
            || p.power != 24 + (p.level - 1) * 3 + p.weaponRank * 4 + p.trades * 9)
        {
            return false;
        }
        p.mood = static_cast<Mood>(mood);
        return true;
    }
}

bool Game::Save(const std::filesystem::path& file) const
{
    if (file.empty() || chunks.size() > 65536 || echoes.size() > 4096)
    {
        return false;
    }
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    if (error)
    {
        return false;
    }
    auto temp = file;
    temp += L".tmp";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    if (!out)
    {
        return false;
    }
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<float>::max_digits10);
    out << "PROJECT13_SAVE 2\n"
        << seed << ' ' << hope << ' ' << dream << ' ' << secretFound << ' ' << rescued << ' ' << fought << ' '
        << exchanged << '\n';
    out << autoFire << ' ' << levelOneComplete << ' ' << bossAwake << ' ' << farmKills << ' ' << learnedDrops << ' '
        << magnetTime << ' ' << boss.hp << '\n';
    WriteLife(out, player);
    out << chunks.size() << '\n';
    for (const auto& entry : chunks)
    {
        const auto& c = entry.second;
        out << c.cell.first << ' ' << c.cell.second << ' ' << c.flags << '\n';
        for (const auto& e : c.enemies)
        {
            out << e.pos.x << ' ' << e.pos.y << ' ' << e.hp << ' ' << e.respawn << '\n';
        }
        out << c.drops.size() << '\n';
        for (const auto& drop : c.drops)
        {
            out << drop.pos.x << ' ' << drop.pos.y << ' ' << static_cast<int>(drop.kind) << ' ' << drop.amount << ' '
                << drop.remaining << '\n';
        }
    }
    out << echoes.size() << '\n';
    for (const auto& e : echoes)
    {
        WriteLife(out, e.memory);
        out << e.pos.x << ' ' << e.pos.y << ' ' << e.origin.x << ' ' << e.origin.y << ' ' << static_cast<int>(e.role)
            << ' ' << e.talks << ' ' << e.met << '\n';
    }
    out << journal.size() << '\n';
    for (const auto& line : journal)
    {
        out << std::quoted(Utf8(line)) << '\n';
    }
    out << "END\n";
    out.flush();
    if (!out || out.tellp() > std::streamoff(16 * 1024 * 1024))
    {
        return false;
    }
    out.close();
    if (!out)
    {
        return false;
    }
    return MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

bool Game::Load(const std::filesystem::path& file)
{
    try
    {
        std::error_code error;
        const auto size = std::filesystem::file_size(file, error);
        if (error || size > 16 * 1024 * 1024)
        {
            return false;
        }
        std::ifstream in(file, std::ios::binary);
        in.imbue(std::locale::classic());
        std::string magic;
        int version = 0;
        if (!(in >> magic >> version) || magic != "PROJECT13_SAVE" || version != 2)
        {
            return false;
        }
        Game next;
        next.chunks.clear();
        next.journal.clear();
        if (!(in >> next.seed >> next.hope >> next.dream >> next.secretFound >> next.rescued >> next.fought
                >> next.exchanged)
            || next.hope < 0 || next.hope > 4)
        {
            return false;
        }
        if (!(in >> next.autoFire >> next.levelOneComplete >> next.bossAwake >> next.farmKills >> next.learnedDrops
                >> next.magnetTime >> next.boss.hp)
            || next.farmKills < 0 || next.farmKills > 1000000 || next.learnedDrops > 15
            || !std::isfinite(next.magnetTime) || next.magnetTime < 0 || next.magnetTime > 12 || next.boss.hp < 0
            || next.boss.hp > BossMaxHp || (next.levelOneComplete && next.bossAwake)
            || (next.bossAwake != (next.boss.hp > 0)) || !ReadLife(in, next.player) || next.player.hp <= 0
            || next.Blocked(next.player.pos))
        {
            return false;
        }
        size_t count = 0;
        if (!(in >> count) || count > 65536)
        {
            return false;
        }
        for (size_t i = 0; i < count; ++i)
        {
            Cell cell;
            unsigned flags = 0;
            if (!(in >> cell.first >> cell.second >> flags) || cell.first < -1002 || cell.first > 1002
                || cell.second < -1002 || cell.second > 1002 || flags > 3 || next.chunks.count(cell))
            {
                return false;
            }
            Chunk c = GenerateChunk(cell, next.seed);
            c.flags = flags;
            for (auto& e : c.enemies)
            {
                if (!(in >> e.pos.x >> e.pos.y >> e.hp >> e.respawn) || !ValidVec(e.pos) || e.hp < 0 || e.hp > 60
                    || !std::isfinite(e.respawn) || e.respawn < 0 || e.respawn > 18 || next.Blocked(e.pos))
                {
                    return false;
                }
            }
            size_t dropCount = 0;
            if (!(in >> dropCount) || dropCount > 128)
            {
                return false;
            }
            for (size_t d = 0; d < dropCount; ++d)
            {
                Drop drop;
                int kind = 0;
                if (!(in >> drop.pos.x >> drop.pos.y >> kind >> drop.amount >> drop.remaining) || !ValidVec(drop.pos)
                    || next.Blocked(drop.pos) || kind < 0 || kind > 3 || drop.amount < 1 || drop.amount > 100
                    || !std::isfinite(drop.remaining) || drop.remaining <= 0 || drop.remaining > 120)
                {
                    return false;
                }
                drop.kind = static_cast<DropKind>(kind);
                c.drops.push_back(drop);
            }
            next.chunks.emplace(cell, c);
        }
        if (!next.chunks.count({0, 0}) || !(in >> count) || count > 4096
            || next.player.id != static_cast<int>(count) + 1)
        {
            return false;
        }
        for (size_t i = 0; i < count; ++i)
        {
            Echo e;
            int role = 0;
            if (!ReadLife(in, e.memory) || e.memory.id != static_cast<int>(i) + 1
                || !(in >> e.pos.x >> e.pos.y >> e.origin.x >> e.origin.y >> role >> e.talks >> e.met)
                || !ValidVec(e.pos) || !ValidVec(e.origin) || next.Blocked(e.pos) || next.Blocked(e.origin) || role < 0
                || role > 2 || e.talks < 0 || e.talks > 1000000)
            {
                return false;
            }
            e.role = static_cast<Role>(role);
            next.echoes.push_back(e);
        }
        if (!(in >> count) || count > 40)
        {
            return false;
        }
        for (size_t i = 0; i < count; ++i)
        {
            std::string line;
            if (!(in >> std::quoted(line)) || line.size() > 8192)
            {
                return false;
            }
            next.journal.push_back(Wide(line));
        }
        if (!(in >> magic) || magic != "END")
        {
            return false;
        }
        in >> std::ws;
        if (!in.eof() || next.Blocked(next.player.pos))
        {
            return false;
        }
        next.camera = next.player.pos;
        next.panel = Panel::None;
        next.savePath = savePath;
        next.invulnerable = 2;
        next.boss.cooldown = 2;
        next.Nearby();
        next.Notice(L"레벨 1 / 성장·드랍·보스·세계·유산 기록을 불러왔습니다.");
        *this = std::move(next);
        return true;
    }
    catch (const std::exception&)
    {
        return false;
    }
}

int RunSelfTests()
{
    int checks = 0;
    const auto require = [&](bool ok, const char* name)
    {
        ++checks;
        if (!ok)
        {
            throw std::runtime_error(name);
        }
    };
    try
    {
        require(CellAt({-.1f, -640.1f}) == Cell{-1, -2}, "negative chunk coordinates");
        auto a = GenerateChunk({-2, 8}, 42), b = GenerateChunk({-2, 8}, 42);
        require(a.hash == b.hash && a.enemies[0].pos.x == b.enemies[0].pos.x, "deterministic generation");
        Game game;
        game.panel = Panel::None;
        require(game.Blocked({190, 190}) && !game.Blocked({320, 380}), "building collision");
        Vec blockedMove{320, 190};
        game.Move(blockedMove, {-160, 0});
        require(blockedMove.x >= 307, "movement does not tunnel through buildings");
        game.keys[' '] = true;
        game.Update(1.f / 60);
        game.ClearInput();
        require(game.player.hits == 0, "whiff does not become a recorded hit");
        Game walk, diagonal;
        walk.panel = diagonal.panel = Panel::None;
        walk.player.pos = diagonal.player.pos = {350, 450};
        walk.keys['d'] = true;
        diagonal.keys['d'] = diagonal.keys['s'] = true;
        walk.Update(1.f / 60);
        diagonal.Update(1.f / 60);
        require(std::abs(walk.player.distance - diagonal.player.distance) < .001f, "normalized diagonal speed");
        const Vec paused = walk.player.pos;
        walk.panel = Panel::Pause;
        walk.Update(1.f / 60);
        require(Length(walk.player.pos - paused) == 0, "pause freezes simulation");
        game.player.pos = {430, 420};
        game.Interact();
        const int shards = game.player.shards;
        game.Interact();
        require(game.player.shards == shards, "single claim reward");
        game.panel = Panel::Citizen;
        game.Choose(1);
        require(game.rescued && game.hope == 2 && game.player.helped == 1 && game.player.shards == 0,
            "aid changes relation and economy");
        game.panel = Panel::Trade;
        game.Choose(1);
        require(
            game.player.maxHp == 80 && game.player.power == 33 && game.player.hp == 80, "exchange payment and reward");
        const int beforeHeal = game.player.hp;
        game.panel = Panel::Trade;
        game.Choose(2);
        require(game.player.hp == beforeHeal && game.player.shards == 0, "cannot heal without payment");
        game.player.mood = Mood::Hope;
        game.Die();
        require(game.echoes.size() == 1 && game.player.id == 2 && game.echoes[0].role == Role::Guardian
                    && game.echoes[0].memory.mood == Mood::Hope,
            "one death creates one inherited life");
        game.panel = Panel::None;
        game.player.hits = 3;
        game.Die();
        require(game.echoes.size() == 2 && game.echoes[1].role == Role::Hunter, "combat role");
        game.panel = Panel::None;
        game.player.pos = {960, 390};
        game.Nearby();
        game.player.facing = {1, 0};
        game.keys[' '] = true;
        game.Update(1.f / 60);
        for (int i = 0; i < 30; ++i)
        {
            game.Update(1.f / 60);
        }
        require(game.player.hits > 0, "ranged attack has actual target damage after travel");
        game.ClearInput();
        game.player.hp = 1;
        auto& enemy = game.chunks.at({1, 0}).enemies[0];
        enemy.hp = 60;
        enemy.windup = .001f;
        enemy.aim = game.player.pos;
        game.invulnerable = 0;
        game.Update(1.f / 60);
        require(game.echoes.size() == 3 && game.player.id == 4, "combat death");

        wchar_t directory[MAX_PATH] = {}, file[MAX_PATH] = {};
        require(GetTempPathW(MAX_PATH, directory) != 0 && GetTempFileNameW(directory, L"p13", 0, file) != 0,
            "temporary save location");

        struct TempCleanup
        {
            std::filesystem::path path;

            ~TempCleanup()
            {
                std::error_code ec;
                std::filesystem::remove(path, ec);
                auto t = path;
                t += L".tmp";
                std::filesystem::remove(t, ec);
            }
        } cleanup{file};

        game.journal.push_back(L"전승 기록 검증");
        require(game.Save(file), "atomic save");
        Game restored;
        require(restored.Load(file) && restored.echoes.size() == 3 && restored.rescued
                    && restored.chunks.at({0, 0}).flags == 1,
            "save round trip");
        require(
            std::find(restored.journal.begin(), restored.journal.end(), L"전승 기록 검증") != restored.journal.end(),
            "Korean journal survives save round trip");
        const int id = restored.player.id;
        {
            std::ofstream broken{std::filesystem::path(file)};
            broken << "PROJECT13_SAVE 999\n";
        }
        require(!restored.Load(file) && restored.player.id == id, "corrupt save leaves live world intact");
        std::cout << checks << " prototype checks passed.\n";
        return RunFarmingTests();
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAILED: " << error.what() << "\n";
        return 1;
    }
}
