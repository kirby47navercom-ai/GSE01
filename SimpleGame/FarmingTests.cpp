#include "stdafx.h"
#include "Game.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <queue>
#include <stdexcept>
#include <windows.h>

namespace
{
    Game QuietGame(Vec position = {320, 420})
    {
        Game game(42);
        game.panel = Panel::None;
        game.autoFire = false;
        game.player.pos = position;
        game.Nearby();
        for (auto& entry : game.chunks)
        {
            for (auto& enemy : entry.second.enemies)
            {
                enemy.hp = 0;
                enemy.respawn = 18;
            }
        }
        return game;
    }

    bool ConnectedField(const Game& game)
    {
        // Flood all walkable sample points in a 3x3 field, including negative chunk seams.
        constexpr int width = 96;
        std::array<bool, width * width> walkable{}, visited{};
        const auto point = [width](int index)
        {
            return Vec{-630.f + (index % width) * 20, -630.f + (index / width) * 20};
        };
        int freeCount = 0, first = -1;
        for (int i = 0; i < width * width; ++i)
        {
            walkable[i] = !game.Blocked(point(i));
            if (walkable[i])
            {
                ++freeCount;
                first = i;
            }
        }
        if (first < 0)
        {
            return false;
        }
        std::queue<int> queue;
        queue.push(first);
        visited[first] = true;
        int reached = 0;
        while (!queue.empty())
        {
            const int current = queue.front();
            queue.pop();
            ++reached;
            for (const Cell step : {Cell{-1, 0}, Cell{1, 0}, Cell{0, -1}, Cell{0, 1}})
            {
                const int x = current % width + step.first, y = current / width + step.second;
                if (x < 0 || y < 0 || x >= width || y >= width)
                {
                    continue;
                }
                const int next = y * width + x;
                if (walkable[next] && !visited[next] && game.ClearPath(point(current), point(next)))
                {
                    visited[next] = true;
                    queue.push(next);
                }
            }
        }
        return reached == freeCount;
    }
}

int RunFarmingTests()
{
    int checks = 0;
    const auto require = [&](bool condition, const char* name)
    {
        ++checks;
        if (!condition)
        {
            throw std::runtime_error(name);
        }
    };
    try
    {
        const Game edgeMap(2 * 7919u);
        require(!edgeMap.Blocked({-550, -530}) && edgeMap.ClearPath({-550, -530}, {-550, -510}),
            "a segment on an exact building edge agrees with point collision");
        for (uint32_t seed = 0; seed < 24; ++seed)
        {
            Game map(seed * 7919u);
            require(ConnectedField(map), "all sampled free space connects across 3x3 chunks");
            require(!map.Blocked(map.player.pos) && !map.InTown(BossSpawn - Vec{420, 0})
                    && map.ClearPath({350, 420}, BossSpawn), "continuous east avenue to a hostile arena");
            for (const Cell cell : map.active)
            {
                const Vec base{cell.first * ChunkSize, cell.second * ChunkSize};
                require(map.ClearPath(base + Vec{350, 0}, base + Vec{350, 640})
                            && map.ClearPath(base + Vec{0, 420}, base + Vec{640, 420}),
                    "reserved cross-streets stay open");
                for (const auto& enemy : map.chunks.at(cell).enemies)
                {
                    require(!map.Blocked(enemy.pos), "enemy spawn is walkable");
                }
            }
        }

        Game shot = QuietGame({900, 420});
        auto& enemies = shot.chunks.at({1, 0}).enemies;
        enemies[0].pos = {1100, 420};
        enemies[1].pos = {1000, 420};
        enemies[0].hp = enemies[1].hp = 60;
        require(shot.AimTarget() == &enemies[1], "aim selects closest visible enemy");
        shot.Update(1.f / 60);
        require(shot.projectiles.empty(), "autofire OFF waits for SPACE");
        shot.autoFire = true;
        shot.Update(1.f / 60);
        require(shot.projectiles.size() == 1 && shot.player.hits == 0, "projectile travels before damage");
        for (int i = 0; i < 10; ++i)
        {
            shot.Update(1.f / 60);
        }
        require(enemies[1].hp < 60 && enemies[0].hp == 60 && shot.player.hits == 1,
            "projectile hits one target and records one actual hit");
        enemies[1].hp = 0;
        enemies[0].pos = shot.player.pos + Vec{ShotRange + 1, 0};
        require(shot.AimTarget() == nullptr, "target beyond maximum range is excluded");

        Game rewards = QuietGame({900, 420});
        auto& victim = rewards.chunks.at({1, 0}).enemies[0];
        for (int i = 0; i < 3; ++i)
        {
            victim.pos = {1100, 420};
            victim.hp = 1;
            rewards.projectiles.push_back({victim.pos + Vec{-20, 0}, {1, 0}, ShotRange, 24});
            rewards.Update(1.f / 60);
            const auto& drops = rewards.chunks.at({1, 0}).drops;
            require(victim.hp == 0 && victim.respawn > 17 && drops.size() == static_cast<size_t>((i + 1) * 2)
                        && drops[drops.size() - 2].kind == DropKind::Soul
                        && drops.back().kind == static_cast<DropKind>(i + 1),
                "drone kills drop soul plus each teaching bonus in order");
        }
        require(rewards.farmKills == 3 && rewards.player.kills == 3 && rewards.player.shards == 6,
            "direct kills award one farming credit and two shards each");

        Game wall = QuietGame({190, 70});
        auto& hidden = wall.chunks.at({0, 0}).enemies[0];
        hidden.pos = {190, 300};
        hidden.hp = 60;
        require(wall.AimTarget() == nullptr, "auto aim cannot see through a building");
        wall.projectiles.push_back({wall.player.pos, {0, 1}, ShotRange, 24});
        wall.Update(.3f);
        require(hidden.hp == 60 && wall.projectiles.empty(), "swept projectile stops at first wall");

        Game range = QuietGame();
        auto& beyond = range.chunks.at({0, 0}).enemies[0];
        beyond.pos = range.player.pos + Vec{350, 0};
        beyond.hp = 60;
        range.projectiles.push_back({range.player.pos, {1, 0}, ShotRange, 24});
        range.Update(.5f);
        require(range.projectiles.empty() && beyond.hp == 60, "projectile lifetime is capped by traveled range");

        Game growth = QuietGame();
        const float initialInterval = growth.FireInterval();
        growth.player.hp = 50;
        growth.AddExperience(65);
        require(growth.player.level == 3 && growth.player.experience == 0 && growth.player.maxHp == 120
                    && growth.player.hp == 90 && growth.player.power == 30 && growth.FireInterval() < initialInterval,
            "multi-level XP increases stats and shortens fire interval");
        growth.player.trades = 3;
        growth.player.weaponRank = 10;
        growth.AddExperience(10000);
        require(growth.player.level == MaxLifeLevel && growth.player.experience == 0 && growth.player.maxHp == 230
                    && growth.player.power == 148 && growth.FireInterval() >= .18f,
            "level cap and trade/weapon modifiers compose");

        Game loot = QuietGame({430, 420});
        loot.Interact();
        require(loot.chunks.at({0, 0}).drops.size() == 4, "starter cache guarantees four teaching drops");
        loot.Interact();
        require(loot.chunks.at({0, 0}).drops.size() == 4, "opening cache twice never duplicates drops");
        for (int i = 0; i < 80; ++i)
        {
            loot.Update(1.f / 60);
        }
        require(loot.learnedDrops == 15 && loot.player.weaponRank == 1 && loot.player.power == 28 && loot.magnetTime > 0
                    && loot.player.experience == 17,
            "auto pickup applies all four effects");
        const int xp = loot.player.experience;
        loot.Update(1.f / 60);
        require(loot.player.experience == xp, "collected drops cannot grant rewards twice");
        loot.player.hp = 40;
        loot.chunks.at({0, 0}).drops.push_back({loot.player.pos, DropKind::Heal, 30, 120});
        loot.Update(1.f / 60);
        require(loot.player.hp == 70, "healing item restores health");

        Game magnet = QuietGame();
        magnet.chunks.at({0, 0}).drops.push_back({magnet.player.pos + Vec{350, 0}, DropKind::Soul, 15, 120});
        magnet.Update(1.f / 60);
        require(magnet.chunks.at({0, 0}).drops.front().pos.x == 670, "outside base radius stays still");
        magnet.magnetTime = 12;
        magnet.Update(1.f / 60);
        require(magnet.chunks.at({0, 0}).drops.front().pos.x < 670, "magnet expands attraction radius");
        magnet.panel = Panel::Pause;
        const float pausedMagnet = magnet.magnetTime;
        magnet.Update(1);
        require(magnet.magnetTime == pausedMagnet, "pause freezes item timers");
        Game blockedLoot = QuietGame({190, 300});
        blockedLoot.magnetTime = 12;
        blockedLoot.chunks.at({0, 0}).drops.push_back({{190, 70}, DropKind::Soul, 15, 120});
        blockedLoot.Update(.1f);
        require(blockedLoot.chunks.at({0, 0}).drops.front().pos.y == 70, "magnet does not pull through walls");

        Game expired = QuietGame();
        expired.chunks.at({0, 0}).drops.push_back({{600, 550}, DropKind::Soul, 15, .001f});
        expired.Update(1.f / 60);
        require(
            expired.chunks.at({0, 0}).drops.empty() && expired.player.experience == 0, "expired drop gives no reward");
        Game respawn = QuietGame({1800, 420});
        auto& waiting = respawn.chunks.at({3, 0}).enemies[0];
        waiting.respawn = .001f;
        respawn.Update(1.f / 60);
        require(waiting.hp == 60, "distant drone respawns after cooldown");
        waiting.hp = 0;
        waiting.respawn = .001f;
        respawn.player.pos = waiting.pos + Vec{30, 0};
        respawn.Nearby();
        respawn.Update(1.f / 60);
        require(waiting.hp == 0, "drone does not respawn on nearby player");

        Game boss = QuietGame();
        boss.farmKills = 6;
        boss.learnedDrops = 15;
        boss.Update(1.f / 60);
        require(!boss.bossAwake, "boss waits for current-life level requirement");
        boss.AddExperience(65);
        boss.learnedDrops = 7;
        boss.Update(1.f / 60);
        require(!boss.bossAwake, "boss waits for every drop type");
        boss.learnedDrops = 15;
        boss.farmKills = 5;
        boss.Update(1.f / 60);
        require(!boss.bossAwake, "boss waits for six direct drone kills");
        boss.farmKills = 6;
        boss.Update(1.f / 60);
        require(boss.bossAwake && boss.boss.hp == BossMaxHp && !boss.levelOneComplete,
            "farming milestones unlock boss without completing level");
        boss.player.pos = BossSpawn + Vec{-180, 0};
        boss.Nearby();
        boss.boss.cooldown = 0;
        boss.Update(1.f / 60);
        require(boss.boss.windup > 1, "boss telegraphs before damaging player");
        boss.boss.aim = boss.player.pos;
        boss.boss.windup = .001f;
        boss.invulnerable = .5f;
        const int hp = boss.player.hp;
        boss.Update(1.f / 60);
        require(boss.player.hp == hp, "dodge invulnerability prevents boss hit");
        boss.boss.hp = 100;
        boss.boss.aim = boss.player.pos;
        boss.boss.windup = .001f;
        boss.invulnerable = 0;
        boss.Update(1.f / 60);
        require(boss.player.hp == hp - 32 && boss.boss.cooldown < 1.3f, "boss phase two hits and accelerates");
        boss.boss.hp = 1;
        boss.projectiles.push_back({boss.boss.pos + Vec{-20, 0}, {1, 0}, ShotRange, 24});
        boss.Update(1.f / 60);
        require(boss.levelOneComplete && !boss.bossAwake && boss.panel == Panel::LevelComplete && boss.hope == 1
                    && boss.player.shards == 8,
            "boss defeat awards level clear exactly once");
        boss.Press(13);
        boss.Update(1.f / 60);
        require(boss.hope == 1 && boss.player.shards == 8, "cleared boss does not respawn or duplicate reward");

        Game death = QuietGame();
        death.AddExperience(65);
        death.player.weaponRank = 2;
        death.RefreshStats();
        death.magnetTime = 12;
        death.farmKills = 6;
        death.learnedDrops = 15;
        death.bossAwake = true;
        death.boss.hp = 40;
        death.Die();
        require(death.player.level == 1 && death.player.weaponRank == 0 && death.magnetTime == 0
                    && death.echoes.size() == 1 && death.echoes[0].memory.level == 3
                    && death.echoes[0].memory.weaponRank == 2 && death.boss.hp == BossMaxHp && death.farmKills == 6
                    && death.learnedDrops == 15,
            "death inherits growth into one NPC and resets current life/boss");

        wchar_t directory[MAX_PATH] = {}, file[MAX_PATH] = {};
        require(GetTempPathW(MAX_PATH, directory) && GetTempFileNameW(directory, L"lvl", 0, file), "test save path");

        struct Cleanup
        {
            std::filesystem::path file;

            ~Cleanup()
            {
                std::error_code error;
                std::filesystem::remove(file, error);
                auto temporary = file;
                temporary += L".tmp";
                std::filesystem::remove(temporary, error);
            }
        } cleanup{file};

        loot.bossAwake = true;
        loot.boss.hp = 180;
        loot.farmKills = 6;
        loot.chunks.at({0, 0}).drops.push_back({{200, 550}, DropKind::Weapon, 1, 90});
        require(loot.Save(file), "save farming state");
        Game restored;
        require(restored.Load(file) && restored.seed == loot.seed && restored.player.weaponRank == 1
                    && restored.player.experience == loot.player.experience && restored.learnedDrops == 15
                    && restored.bossAwake && restored.boss.hp == 180 && Length(restored.boss.pos - BossSpawn) == 0
                    && restored.magnetTime == loot.magnetTime
                    && restored.chunks.at({0, 0}).drops.size() == 1,
            "growth loot magnet boss and seed round trip");
        require(boss.Save(file) && restored.Load(file) && restored.levelOneComplete && !restored.bossAwake
                    && restored.boss.hp == 0 && restored.hope == 1,
            "boss completion and rewards survive save round trip");
        {
            std::ofstream invalid{std::filesystem::path(file)};
            invalid << "PROJECT13_SAVE 1\n";
        }
        require(!restored.Load(file) && restored.levelOneComplete && restored.hope == 1,
            "old/invalid save never replaces active game");
        std::cout << checks << " level-one checks passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "LEVEL ONE FAILED: " << error.what() << "\n";
        return 1;
    }
}
