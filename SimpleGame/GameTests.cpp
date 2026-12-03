#include "stdafx.h"
#include "Game.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <windows.h>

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
        {
            Game notebook;
            notebook.panel = Panel::None;
            notebook.Press('n');
            notebook.Press(']');
            require(notebook.showSociety && notebook.societyPage == 1, "resident notebook advances a page");
            notebook.Release(']');
            notebook.Press('[');
            require(notebook.societyPage == 0, "resident notebook returns a page");
        }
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
        game.player.pos = BossSpawn;
        game.Nearby();
        for (Cell cell : game.active)
        {
            for (Enemy& other : game.chunks.at(cell).enemies)
            {
                other.hp = 0;
                other.respawn = 18;
            }
        }
        auto& enemy = game.chunks.at(CellAt(BossSpawn)).enemies[0];
        enemy = {};
        enemy.pos = game.player.pos + Vec{180, 0};
        require(!game.InTown(game.player.pos) && game.AimTarget() == &enemy, "visible living ranged fixture");
        game.autoFire = false;
        game.player.facing = {1, 0};
        game.keys[' '] = true;
        game.Update(1.f / 60);
        require(game.projectiles.size() == 1 && enemy.hp == 60 && game.player.hits == 0, "shot leaves barrel");
        const float firstX = game.projectiles.front().pos.x;
        game.keys[' '] = false;
        game.Update(1.f / 60);
        require(game.projectiles.size() == 1 && game.projectiles.front().pos.x > firstX, "shot travels");
        for (int i = 0; i < 20; ++i)
        {
            game.Update(1.f / 60);
        }
        require(enemy.hp == 60 - game.player.power && game.player.hits == 1 && game.projectiles.empty(),
            "actual damage records one hit");
        game.ClearInput();
        game.player.hp = 1;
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
