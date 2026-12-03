#include "stdafx.h"
#include "Game.h"
#include <algorithm>

namespace
{
    float SegmentBox(Vec from, Vec to, Vec low, Vec high)
    {
        float enter = 0, leave = 1;
        const Vec delta = to - from;
        const auto slab = [&](float start, float step, float minimum, float maximum)
        {
            if (std::abs(step) < .00001f)
            {
                return start > minimum && start < maximum;
            }
            float a = (minimum - start) / step, b = (maximum - start) / step;
            if (a > b)
            {
                std::swap(a, b);
            }
            enter = (std::max)(enter, a);
            leave = (std::min)(leave, b);
            // Match Blocked's open collision bounds: sliding on an exact edge is legal.
            return enter < leave;
        };
        if (!slab(from.x, delta.x, low.x, high.x) || !slab(from.y, delta.y, low.y, high.y))
        {
            return 2.f;
        }
        return enter;
    }

    float SegmentEnemy(Vec from, Vec to, Vec center)
    {
        const Vec delta = to - from, offset = from - center;
        const float a = delta.x * delta.x + delta.y * delta.y;
        const float c = offset.x * offset.x + offset.y * offset.y - 18.f * 18.f;
        if (c <= 0)
        {
            return 0;
        }
        const float b = offset.x * delta.x + offset.y * delta.y;
        const float discriminant = b * b - a * c;
        if (a < .00001f || discriminant < 0)
        {
            return 2;
        }
        const float t = (-b - std::sqrt(discriminant)) / a;
        return t >= 0 && t <= 1 ? t : 2;
    }
}

int ExperienceForLevel(int level)
{
    return 25 + (std::clamp(level, 1, MaxLifeLevel) - 1) * 15;
}

const wchar_t* DropName(DropKind kind)
{
    const wchar_t* names[] = {L"영혼석", L"무기 강화", L"회복 팩", L"자석"};
    return names[static_cast<int>(kind)];
}

float Game::FireInterval() const
{
    return (std::max)(.18f, .7f * std::pow(.92f, static_cast<float>(player.level - 1)));
}

float Game::PickupRadius() const
{
    return magnetTime > 0 ? 450.f : 90.f + (player.level - 1) * 4.f;
}

float Game::MoveSpeed() const
{
    return BaseWalkSpeed + (std::min)(10, player.level - 1) * 3.f;
}

void Game::RefreshStats()
{
    player.maxHp = 100 + (player.level - 1) * 10 - player.trades * 20;
    player.power = 24 + (player.level - 1) * 3 + player.weaponRank * 4 + player.trades * 9;
    player.hp = std::clamp(player.hp, 0, player.maxHp);
}

void Game::AddExperience(int amount)
{
    if (amount <= 0 || player.level >= MaxLifeLevel)
    {
        return;
    }
    player.experience += (std::min)(amount, 10000);
    bool leveled = false;
    while (player.level < MaxLifeLevel && player.experience >= ExperienceForLevel(player.level))
    {
        player.experience -= ExperienceForLevel(player.level);
        ++player.level;
        RefreshStats();
        player.hp = (std::min)(player.maxHp, player.hp + 20);
        leveled = true;
    }
    if (player.level == MaxLifeLevel)
    {
        player.experience = 0;
    }
    if (leveled)
    {
        player.mood = Mood::Hope;
        Notice(L"레벨 " + std::to_wstring(player.level) + L" / 최대 체력·공격·이동·습득 증가, 발사 간격 감소");
    }
}

float Game::TraceWall(Vec from, Vec to, float padding) const
{
    const Cell a = CellAt(from), b = CellAt(to);
    float first = 2;
    for (int y = (std::min)(a.second, b.second) - 1; y <= (std::max)(a.second, b.second) + 1; ++y)
    {
        for (int x = (std::min)(a.first, b.first) - 1; x <= (std::max)(a.first, b.first) + 1; ++x)
        {
            for (const auto& building : Buildings({x, y}, seed))
            {
                if (building.w <= 0)
                {
                    continue;
                }
                const Vec extent{building.w * .5f + padding, building.d * .5f + padding};
                first = (std::min)(first, SegmentBox(from, to, building.center - extent, building.center + extent));
            }
        }
    }
    return first;
}

bool Game::ClearPath(Vec from, Vec to, float padding) const
{
    return TraceWall(from, to, padding) > 1.f;
}

const Enemy* Game::AimTarget()
{
    const Enemy* target = nullptr;
    float nearest =
        (chapter.runeReady && chapter.rune == LetterChapter::Rune::Return ? ShotRange * 1.5f : ShotRange) + .001f;
    const auto consider = [&](const Enemy& enemy)
    {
        const float distance = Length(enemy.pos - player.pos);
        if (enemy.hp > 0 && distance < nearest && ClearPath(player.pos, enemy.pos, 4))
        {
            nearest = distance;
            target = &enemy;
        }
    };
    for (const auto& cell : active)
    {
        for (const auto& enemy : chunks.at(cell).enemies)
        {
            consider(enemy);
        }
    }
    if (bossAwake)
    {
        consider(boss);
    }
    VisitNearbyResidents(player.pos, nearest, [&](Resident& npc, int)
    {
        if (pkMode || npc.hostility > 0 || (npc.intent == Intent::Raid && !InTown(npc.body.pos)))
            consider(npc.body);
    });
    return target;
}

void Game::SpawnDrop(Vec position, DropKind kind, int amount)
{
    // Enemy positions are walkable; a scatter offset may land on a wall, so fall back to the player.
    if (!ChapterAllows(position) || Blocked(position))
    {
        position = player.pos;
    }
    const Cell cell = CellAt(position);
    if (!chunks.count(cell))
    {
        chunks.emplace(cell, GenerateChunk(cell, seed));
    }
    auto& drops = chunks.at(cell).drops;
    if (drops.size() < 128)
    {
        drops.push_back({position, kind, amount, 120});
    }
}

void Game::UpdateProjectiles(float dt)
{
    for (auto& projectile : projectiles)
    {
        const float travel = (std::min)(projectile.remaining, 720.f * dt);
        const Vec next = projectile.pos + projectile.direction * travel;
        const float wall = TraceWall(projectile.pos, next, 4);
        struct Contact { float t = 2; Enemy* enemy = nullptr; int id = 0; };
        Contact first, second;
        const auto consider = [&](Enemy& enemy, int id)
        {
            if (enemy.hp <= 0 || projectile.passedTarget == id) return;
            const float t = SegmentEnemy(projectile.pos, next, enemy.pos);
            if (t > 1 || t >= wall) return;
            if (t < first.t) { second = first; first = {t, &enemy, id}; }
            else if (t < second.t) second = {t, &enemy, id};
        };
        for (const auto& cell : active)
        {
            auto& enemies = chunks.at(cell).enemies;
            const int base = 1024 + ((cell.first + 1002) * 2005 + cell.second + 1002) * 2;
            for (int i = 0; i < static_cast<int>(enemies.size()); ++i) consider(enemies[i], base+i);
        }
        if (bossAwake) consider(boss, 1);
        VisitNearbyResidents((projectile.pos + next) * .5f, travel * .5f + 18.f, [&](Resident& npc, int index)
        {
            if (pkMode || npc.hostility > 0 || (npc.intent == Intent::Raid && !InTown(npc.body.pos)))
                consider(npc.body, 2 + index);
        });
        projectile.lastTravel = travel;
        projectile.pos = next;
        projectile.remaining -= travel;
        if (wall <= 1) projectile.remaining = 0;
        for (const auto& contact : {first, second})
        {
            if (!contact.enemy) break;
            const int previousHp = contact.enemy->hp;
            Hit(*contact.enemy, projectile.damage);
            const bool damaged = contact.enemy->hp < previousHp;
            if (damaged) player.hits = (std::min)(1000000, player.hits + 1);
            if (panel != Panel::None) { projectiles.clear(); return; }
            if (!damaged || !projectile.pierces) { projectile.remaining = 0; break; }
            projectile.pierces = false;
            projectile.passedTarget = contact.id;
        }
    }
    projectiles.erase(std::remove_if(projectiles.begin(),
                          projectiles.end(),
                          [](const Projectile& p)
                          {
                              return p.remaining <= 0;
                          }),
        projectiles.end());
}

void Game::UpdateDrops(float dt)
{
    for (const auto& cell : active)
    {
        auto& drops = chunks.at(cell).drops;
        for (auto& drop : drops)
        {
            drop.remaining -= dt;
            const Vec delta = player.pos - drop.pos;
            const float distance = Length(delta);
            if (drop.remaining <= 0 || distance > PickupRadius() || !ClearPath(drop.pos, player.pos))
            {
                continue;
            }
            if (distance > 18)
            {
                Move(drop.pos, Unit(delta) * (std::min)(distance, (magnetTime > 0 ? 700.f : 340.f) * dt));
            }
            if (Length(player.pos - drop.pos) > 18)
            {
                continue;
            }
            learnedDrops |= 1u << static_cast<unsigned>(drop.kind);
            switch (drop.kind)
            {
            case DropKind::Soul:
                AddExperience(drop.amount);
                break;
            case DropKind::Weapon:
                if (player.weaponRank < 10)
                {
                    player.weaponRank = (std::min)(10, player.weaponRank + drop.amount);
                    RefreshStats();
                    Notice(L"무기 강화 +" + std::to_wstring(player.weaponRank) + L" / 공격력 "
                           + std::to_wstring(player.power));
                }
                else
                {
                    AddExperience(15);
                }
                break;
            case DropKind::Heal:
                if (player.hp < player.maxHp)
                {
                    const int restored = (std::min)(player.maxHp - player.hp, drop.amount);
                    player.hp += restored;
                    Notice(L"회복 팩 / 체력 +" + std::to_wstring(restored));
                }
                else
                {
                    AddExperience(5);
                    Notice(L"체력이 가득 차 회복 팩을 경험치 +5로 전환했어.");
                }
                break;
            case DropKind::Magnet:
                magnetTime = 12;
                Notice(L"자석 활성화 / 12초 동안 반경 450의 보이는 아이템을 끌어당겨.");
                break;
            }
            drop.remaining = 0;
        }
        drops.erase(std::remove_if(drops.begin(),
                        drops.end(),
                        [](const Drop& drop)
                        {
                            return drop.remaining <= 0;
                        }),
            drops.end());
    }
}

void Game::CheckLevelOne()
{
    if (chapter.enabled)
    {
        return;
    }
    if (!levelOneComplete && !bossAwake && farmKills >= 6 && player.level >= 3 && learnedDrops == 15)
    {
        boss = Enemy{};
        boss.pos = BossSpawn;
        boss.hp = BossMaxHp;
        boss.cooldown = 2;
        bossAwake = true;
        Notice(Objective() + L" · 붉은 공격 예고를 Q로 피하세요.");
    }
}

void Game::UpdateBoss(float dt)
{
    chapter.impactTime = (std::max)(0.f, chapter.impactTime - dt);
    if (!BossInRange())
    {
        return;
    }
    boss.flash = (std::max)(0.f, boss.flash - dt);
    boss.shieldFlash = (std::max)(0.f, boss.shieldFlash - dt);
    boss.cooldown = (std::max)(0.f, boss.cooldown - dt);
    if (InTown(player.pos))
    {
        boss.windup = 0;
        chapter.stampStep = 0;
        return;
    }
    if (boss.windup > 0)
    {
        boss.windup -= dt;
        if (boss.windup <= 0)
        {
            boss.cooldown = boss.hp <= BossMaxHp / 2 ? 1.2f : 2.f;
            if (chapter.enabled && chapter.stampStep != 1)
            {
                chapter.recovery = boss.cooldown;
            }
            const bool twins = chapter.stage == LetterChapter::Stage::Twins;
            if (twins)
            {
                chapter.impactAim = boss.aim;
                chapter.impactSeal = chapter.stampStep;
                chapter.impactTime = .13f;
            }
            const Vec delta = player.pos - boss.aim;
            const Vec offset{LetterChapter::TwinOffset, 0};
            const bool struck = chapter.stampStep ? Length(delta) < LetterChapter::TwinRadius : twins ? (Length(delta - offset) < LetterChapter::TwinRadius ||
                Length(delta + offset) < LetterChapter::TwinRadius) : Length(delta) < BossWaveRadius;
            if (struck && !EvadesHit())
            {
                player.hp = (std::max)(0, player.hp - 32);
                invulnerable = .7f;
                player.mood = Mood::Fear;
                if (player.hp == 0)
                {
                    Die(twins ? LetterChapter::Cause::Gemini : LetterChapter::Cause::Sentinel);
                    return;
                }
            }
            if (chapter.stampStep == 1)
            {
                chapter.stampStep = 2;
                boss.aim = player.pos;
                boss.windup = .58f;
            }
            else chapter.stampStep = 0;
        }
        return;
    }
    if (Length(boss.pos - player.pos) <= 420 && boss.cooldown <= 0)
    {
        chapter.stampStep = chapter.stage == LetterChapter::Stage::Twins && boss.hp <= BossMaxHp / 2 ? 1 : 0;
        boss.aim = player.pos;
        boss.windup = 1.1f;
    }
    // The sentinel holds the open arena. It cannot chase the player into narrow streets.
}
