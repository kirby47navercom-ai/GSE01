#include "stdafx.h"
#include "Game.h"
#include <iostream>
#include <stdexcept>
#include <windows.h>

int RunLetterChapterTests()
{
    using namespace LetterChapter;
    const auto require = [](bool value, const char* test)
    {
        if (!value)
        {
            throw std::runtime_error(test);
        }
    };
    std::filesystem::path save;
    try
    {
        for (uint32_t seed = 0; seed < 24; ++seed)
        {
            Game g(seed * 7919);
            g.StartLetterChapter();
            require(g.active.size() == 25 && !g.ChapterAllows({28 * ChunkSize, 420}), "finite open world");
            for (int village = 0; village < VillageCount; ++village)
            {
                require(g.ChapterAllows(VillageCenter(village)), "all seven villages accessible before the letter");
            }
            g.player.pos = {620, 420};
            g.Move(g.player.pos, {60, 0});
            require(g.player.pos.x > 650, "walk across the former side wall");
            require(g.ClearPath({350, 420}, Archive) && g.ClearPath({350, Shop.y}, Shop)
                        && g.ClearPath({350, Sender.y}, Sender),
                "seeded chapter objectives reachable via center lane");
            require(
                !g.Blocked(Postbox) && !g.Blocked(Sentinel) && !g.Blocked(Night), "walkable event and boss positions");
        }
        Game g(42);
        g.StartLetterChapter();
        g.Press(13);
        g.player.pos = Sender;
        g.Interact();
        require(g.panel == Panel::Letter, "sender opens story scene");
        g.Choose(1);
        require(g.chapter.stage == Stage::Route && g.player.shards == 3, "accept letter and stipend");
        g.player.pos = {350, -800};
        g.Nearby();
        require(g.chunks.at({0, -4}).enemies[0].hp == 0, "unselected route has no ambush");
        g.player.pos = Shop;
        g.Interact();
        require(g.panel == Panel::LetterShop, "shop accessible");
        g.Choose(1);
        g.player.pos = Archive;
        require(g.chapter.rune == Rune::Split && g.player.shards == 0 && !g.ChapterInteract(),
            "visiting the archive before delivery does not complete the story");
        require(g.chunks.at({0, -4}).enemies[0].hp == 60, "shop route activates already visible ambush");
        g.player.pos = Sentinel + Vec{0, 230};
        g.Nearby();
        g.UpdateChapter(0);
        g.chapter.runeReady = true;
        g.Update(1.f / 60);
        require(g.projectiles.size() == 3 && !g.chapter.runeReady, "split rune emits two additional projectiles once");
        g.player.pos = Postbox;
        require(!g.ChapterInteract(), "no postbox without an earlier record");
        g.player.shards = 9;
        g.player.weaponRank = 2;
        g.RefreshStats();
        g.Die(Cause::Beast);
        require(g.panel == Panel::Death && g.chapter.stage == Stage::Letter && g.chapter.rune == Rune::None
                    && g.player.shards == 0 && g.player.weaponRank == 0 && !g.chunks.count(Cell{0, -14}),
            "death resets run and inventory");
        require(g.echoes.size() == 1 && g.echoes[0].cause == Cause::Beast && g.echoes[0].route == Route::Shop
                    && g.echoes[0].rune == Rune::Split && g.echoes[0].memory.pos.y == Postbox.y,
            "book records actual death");
        save = std::filesystem::temp_directory_path()
               / (L"project13-letter-test-" + std::to_wstring(GetCurrentProcessId()) + L"-"
                   + std::to_wstring(GetTickCount64()) + L".txt");
        Game loaded;
        {
            Game background(42);
            background.StartLetterChapter();
            background.player.pos = VillageCenter(1);
            background.Nearby();
            const size_t originalChunks = background.chunks.size();
            background.UpdateResidents(1.f / 60);
            require(background.chunks.size() == originalChunks,
                "background hunters do not extend the finite chapter save map");
            require(background.Save(save) && loaded.Load(save) && loaded.chapter.enabled
                        && CellAt(loaded.player.pos) == CellAt(VillageCenter(1)),
                "chapter restores exploration in another village before accepting the letter");
        }
        require(
            g.Save(save) && loaded.Load(save) && loaded.panel == Panel::Death && loaded.echoes[0].cause == Cause::Beast,
            "v6 death book round trip");
        g.Press(13);
        require(g.panel == Panel::Briefing, "new run returns to separate briefing");
        g.Press(13);
        require(g.panel == Panel::None, "new briefing can be dismissed");
        g.Press('\t');
        g.Press('1');
        require(g.chapter.postboxClue, "reading the archived route opens the clue");
        g.Press('\t');
        g.player.pos = Sender;
        g.Interact();
        g.Choose(1);
        g.player.pos = Night;
        g.Interact();
        require(g.panel == Panel::LetterSignal, "night event accessible");
        g.Choose(1);
        require(g.chapter.route == Route::Night && g.chapter.rune == Rune::Return && g.player.shards == 3,
            "night route preserves stipend and equips distinct rune");
        for (Vec relay : Relays)
        {
            g.player.pos = relay;
            g.UpdateChapter(0);
        }
        g.player.pos = Postbox;
        require(g.ChapterInteract() && g.chapter.hiddenMail, "book unlocks postbox");
        require(!g.ChapterInteract(), "postbox reward is one-time");
        g.player.pos = Sentinel + Vec{0, 230};
        g.Nearby();
        g.autoFire = false;
        g.Update(1.f / 60);
        require(g.bossAwake, "approaching the encounter wakes the sentinel");
        g.chapter.runeReady = true;
        g.Press(' ');
        g.Update(1.f / 60);
        g.Release(' ');
        require(g.projectiles.size() == 1 && g.projectiles[0].remaining > ShotRange && !g.chapter.runeReady,
            "return rune extends one shot");
        g.projectiles.clear();
        g.projectiles.push_back({g.boss.pos, {0, -1}, ShotRange, BossMaxHp});
        g.Update(1.f / 60);
        require(g.boss.hp == BossMaxHp, "shield absorbs projectile outside recovery");
        g.boss.windup = .001f;
        g.boss.aim = Sentinel;
        const int hp = g.player.hp;
        g.Update(1.f / 60);
        require(g.player.hp == hp && g.chapter.recovery > 0, "dodged telegraph opens recovery");
        g.projectiles.push_back({g.boss.pos, {0, -1}, ShotRange, BossMaxHp});
        g.Update(1.f / 60);
        require(g.chapter.stage == Stage::Delivery && g.ChapterAllows(Archive) && !g.levelOneComplete,
            "beating sentinel opens archive, but delivery completes the chapter");
        g.player.pos = Archive;
        g.Nearby();
        require(g.ChapterInteract() && g.panel == Panel::LevelComplete && g.levelOneComplete, "deliver the letter");
        require(g.Save(save) && loaded.Load(save) && loaded.panel == Panel::LevelComplete && loaded.chapter.hiddenMail,
            "v6 completion and cosmetic unlock round trip");
        g.Press(13);
        require(
            g.panel == Panel::Briefing && g.chapter.hiddenMail && g.echoes.size() == 1 && g.chapter.rune == Rune::None,
            "another run retains knowledge, not power");
        std::error_code cleanup;
        std::filesystem::remove(save, cleanup);
        std::cout << "PASS: letter routes, gates, combat, inheritance and v6 save round trips\n";
        return 0;
    }
    catch (const std::exception& e)
    {
        if (!save.empty())
        {
            std::error_code cleanup;
            std::filesystem::remove(save, cleanup);
        }
        std::cerr << "Letter chapter test failed: " << e.what() << '\n';
        return 1;
    }
}
