#include "stdafx.h"
#include "Game.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <windows.h>

namespace
{
    // Same seeded walk, 60 Hz simulation and unmodified game input on each route.
    int MeasureRoad(LetterChapter::Route route)
    {
        using namespace LetterChapter;
        Game run(42);
        run.StartLetterChapter();
        run.Press(13);
        run.player.pos = Sender;
        run.Press('e');
        run.Press('1');
        run.player.pos = route == Route::Shop ? Shop : Night;
        run.Nearby();
        run.Press('e');
        run.Press('1');
        if (run.chapter.route != route || run.message.find(RuneName(run.chapter.rune)) == std::wstring::npos)
            throw std::runtime_error("road setup or rune hint overwritten");
        run.autoFire = true;
        run.Press(route == Route::Shop ? 'a' : 'w');
        int fights = 0, lastHit = -600, frame = 0;
        for (; frame < 5400 && !run.bossAwake && run.panel == Panel::None; ++frame)
        {
            if (run.player.pos.x < 352 && run.keys['a'])
            {
                run.Release('a');
                run.Press('w');
            }
            const int before = run.player.hits;
            run.Update(1.f / 60);
            if (run.player.hits > before)
            {
                if (frame - lastHit > 120) ++fights;
                lastHit = frame;
            }
        }
        if (!run.bossAwake || run.chapter.heardSignals != 3 || run.player.hp <= 0)
            throw std::runtime_error("north road traversal");
        std::cout << "ROUTE seed=42 " << (route == Route::Shop ? "shop" : "night")
                  << " seconds=" << frame / 60.f << " combat_groups=" << fights << '\n';
        return fights;
    }
}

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
        g.player.pos = Shop;
        require(g.Prompt().find(L"등가교환") == std::wstring::npos, "closed chapter shop has no trade prompt");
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
            Game menu(71);
            menu.StartLetterChapter();
            menu.savePath = save;
            menu.RequestSave();
            require(loaded.Load(save) && loaded.panel == Panel::Briefing, "save during opening restores briefing");
            menu.Press(13);
            menu.player.pos = {350, 180};
            menu.player.hp -= 9;
            menu.Press('w');
            menu.Press(27);
            const auto pausedClock = menu.clock, pausedSociety = menu.societyTime;
            const auto npcPosition = menu.residents.front().body.pos;
            const auto cooldown = menu.boss.cooldown;
            menu.Press('\t');
            menu.Update(1);
            menu.Press('\t');
            require(menu.panel == Panel::Pause, "pause archive tab restores pause");
            menu.Press('\t');
            menu.Press(27);
            menu.Update(1);
            require(menu.panel == Panel::Pause && menu.clock == pausedClock && menu.societyTime == pausedSociety
                        && Length(menu.residents.front().body.pos - npcPosition) == 0 && menu.boss.cooldown == cooldown
                        && !menu.keys['w'], "pause archive escape freezes world and clears movement");
            menu.RequestSave();
            require(menu.slotStatus == L"저장 완료", "F5 reports immediately while paused");
            menu.player.hp = 2;
            menu.RequestLoad();
            require(menu.slotStatus.empty(), "new F9 prompt clears previous save status");
            menu.Press(27);
            require(menu.panel == Panel::Pause && menu.player.hp == 2 && menu.slotStatus.find(L"취소") != std::wstring::npos,
                "cancel load returns to original pause and life");
            menu.RequestLoad();
            menu.Press(13);
            require(menu.panel == Panel::None && menu.chapter.stage == Stage::Letter && menu.player.pos.y == 180
                        && menu.player.hp == menu.player.maxHp - 9 && menu.slotStatus == L"불러오기 완료",
                "uncollected letter resumes at saved position after briefing");
            menu.Press('\t');
            menu.Press(27);
            require(menu.panel == Panel::None, "archive opened from play restores play");
            menu.player.pos = Sender;
            menu.Interact();
            menu.Choose(1);
            require(menu.Save(save) && loaded.Load(save) && loaded.panel == Panel::None
                        && loaded.chapter.stage == Stage::Route && loaded.player.shards == 3,
                "accepted letter restores before choosing route");
            menu.player.pos = Night;
            menu.Interact();
            menu.Choose(1);
            menu.Press('d');
            menu.Press('q');
            menu.Update(1.f / 60);
            require(menu.dash > 0 && menu.Save(save) && loaded.Load(save) && loaded.dash == menu.dash
                        && loaded.dashCooldown == menu.dashCooldown && loaded.invulnerable == menu.invulnerable
                        && Length(loaded.dashDirection - menu.dashDirection) == 0
                        && Length(loaded.player.pos - menu.player.pos) == 0 && loaded.chapter.rune == Rune::Return,
                "active dash, route rune and position round trip");
            menu.Press(27);
            std::filesystem::remove(save);
            menu.RequestLoad();
            menu.Press(13);
            require(menu.panel == Panel::Pause && menu.slotStatus == L"저장 파일이 없어요.", "missing slot recovers pause");
            std::ofstream(save) << "corrupted";
            menu.RequestLoad();
            menu.Press(13);
            require(menu.panel == Panel::Pause && menu.chapter.stage == Stage::Road && menu.player.shards == 3
                        && menu.slotStatus.find(L"손상") != std::wstring::npos, "invalid slot preserves world and pause");
            menu.savePath = save / L"unwritable.txt";
            menu.RequestSave();
            require(menu.slotStatus.find(L"저장 실패") != std::wstring::npos, "F5 failure reported inside pause");
        }
        {
            Game background(42);
            background.StartLetterChapter();
            background.chapter.stage = Stage::Road;
            background.chapter.route = Route::Night;
            background.chapter.rune = Rune::Return;
            auto witness = std::find_if(background.residents.begin(), background.residents.end(),
                [](const Resident& npc) { return npc.villageId == 1; });
            require(witness != background.residents.end(), "side village has a postal witness");
            background.player.pos = witness->body.pos;
            background.DreamAction('i');
            require(background.chapter.postboxClue, "side village can reveal the postbox without a death book");
            auto& remote = background.chunks[{3, 0}];
            remote = GenerateChunk({3, 0}, background.seed);
            remote.enemies[0].hp = 0;
            background.player.pos = VillageCenter(1);
            background.Nearby();
            const size_t originalChunks = background.chunks.size();
            background.UpdateResidents(1.f / 60);
            require(remote.enemies[0].hp == 0, "unloaded chapter hunting grounds stay cleared");
            require(background.chunks.size() == originalChunks,
                "background hunters do not extend the finite chapter save map");
            require(background.Save(save) && loaded.Load(save) && loaded.chapter.enabled && loaded.chapter.postboxClue
                        && CellAt(loaded.player.pos) == CellAt(VillageCenter(1)),
                "chapter restores exploration and local rumor in another village");
            background.projectiles.push_back({background.player.pos, {1,0}, 12.f, 24});
            background.attackCooldown = .25f;
            require(background.Save(save) && loaded.Load(save) && loaded.projectiles.size() == 1 &&
                loaded.projectiles[0].remaining == 12.f && loaded.attackCooldown == .25f, "in-flight shot round trip");
            background.projectiles.clear();
            require(background.Save(save), "fixture for legacy slots");
            std::ifstream current(save);
            std::string legacy6, legacy7, line;
            while (std::getline(current, line))
            {
                if (line.rfind("COUNCIL ", 0) == 0 || line.rfind("TOWN ", 0) == 0 ||
                    line.rfind("GEAR ", 0) == 0 || line.rfind("FIELD ", 0) == 0) continue;
                if (line.rfind("BRIEFING ", 0) != 0 && line.rfind("COMBAT ", 0) != 0 && line.rfind("REPLIES ", 0) != 0 && line.rfind("PRECISION ", 0) != 0 && line.rfind("STAMP ", 0) != 0)
                {
                    legacy7 += (line == "PROJECT13_SAVE 15" ? "PROJECT13_SAVE 7" : line) + "\n";
                    if (line.rfind("SENTINEL ", 0) != 0)
                        legacy6 += (line == "PROJECT13_SAVE 15" ? "PROJECT13_SAVE 6" : line) + "\n";
                }
            }
            current.close();
            std::ofstream(save, std::ios::binary) << legacy7;
            require(loaded.Load(save) && loaded.chapter.rune == Rune::Return, "previous v7 slot remains readable");
            std::ofstream(save, std::ios::binary) << legacy6;
            require(loaded.Load(save) && loaded.chapter.rune == Rune::Return, "previous v6 slot remains readable");
        }
        require(
            g.Save(save) && loaded.Load(save) && loaded.panel == Panel::Death && loaded.echoes[0].cause == Cause::Beast,
            "death book round trip");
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
        g.player.hits = 2;
        const int killsBeforeSentinel = g.player.kills;
        g.projectiles.push_back({g.boss.pos, {0, -1}, ShotRange, BossMaxHp});
        g.Update(1.f / 60);
        require(g.player.kills == killsBeforeSentinel, "blocked shot earns no kill credit");
        require(g.boss.hp == BossMaxHp && g.player.hits == 2 && g.boss.shieldFlash > 0 && g.boss.flash == 0,
            "blocked shot flashes shield and earns no hit credit");
        {
            Game shielded = g;
            shielded.Die(Cause::Sentinel);
            require(shielded.echoes.back().memory.hits == 2 && shielded.echoes.back().role == Role::Wanderer,
                "shielded shot cannot promote the death book to hunter");
            Game dodge = g;
            dodge.boss.windup = .01f;
            dodge.boss.aim = dodge.player.pos;
            const int before = dodge.player.hp;
            dodge.Press('q');
            dodge.Update(1.f / 60);
            require(dodge.chapter.preciseRune && dodge.player.hp == before && dodge.chapter.recovery > 0 && dodge.dash > 0,
                "Q avoids the wave while still inside its radius");
            for (float offset : {BossWaveRadius - 1.f, BossWaveRadius, BossWaveRadius + 1.f})
            {
                Game edge = g;
                edge.boss.windup = .01f;
                edge.boss.aim = edge.player.pos + Vec{offset, 0};
                edge.invulnerable = 0;
                edge.Update(1.f / 60);
                require(edge.player.hp == before - (offset < BossWaveRadius ? 32 : 0),
                    "wave damage matches displayed boundary");
            }
        }
        g.boss.windup = .001f;
        g.boss.aim = Sentinel;
        require(g.Save(save) && loaded.Load(save) && loaded.boss.windup == g.boss.windup
                    && loaded.boss.aim.y == Sentinel.y && loaded.invulnerable == g.invulnerable,
            "save retains pending sentinel strike and immunity");
        const int hp = g.player.hp;
        g.Update(1.f / 60);
        require(g.player.hp == hp && g.chapter.recovery > 0, "dodged telegraph opens recovery");
        require(g.Save(save) && loaded.Load(save) && loaded.chapter.recovery == g.chapter.recovery,
            "save retains counterattack window");
        g.projectiles.push_back({g.boss.pos, {0, -1}, ShotRange, 10});
        g.Update(1.f / 60);
        require(g.boss.hp == BossMaxHp - 10 && g.boss.flash > 0 && g.boss.shieldFlash == 0 && g.player.hits == 3,
            "counterattack records a damaging hit with ordinary hit feedback");
        {
            Game hunter = g;
            hunter.Die(Cause::Sentinel);
            require(hunter.echoes.back().memory.hits == 3 && hunter.echoes.back().role == Role::Hunter,
                "three damaging hits promote the death book to hunter");
        }
        g.projectiles.push_back({g.boss.pos, {0, -1}, ShotRange, BossMaxHp});
        g.Update(1.f / 60);
        require(g.player.kills == killsBeforeSentinel + 1, "sentinel defeat credits one player kill");
        require(g.chapter.stage == Stage::Delivery && g.ChapterAllows(Archive) && !g.levelOneComplete,
            "beating sentinel opens archive, but delivery completes the chapter");
        g.player.pos = Archive;
        g.Nearby();
        g.Press('e');
        require(g.panel == Panel::LevelComplete && g.levelOneComplete, "deliver the letter with E");
        require(g.Save(save) && loaded.Load(save) && loaded.panel == Panel::LevelComplete && loaded.chapter.hiddenMail
                    && loaded.chapter.heardSignals == 3 && loaded.chapter.postboxClue && loaded.levelOneComplete
                    && loaded.echoes.size() == g.echoes.size() && loaded.player.hp == g.player.hp,
            "completion and cosmetic unlock round trip");
        g.Press(13);
        require(g.chapter.stage == Stage::Replies && g.panel == Panel::None, "first delivery leads to two replies");
        for (int town : {3 - g.ReplyVillage(), g.ReplyVillage()})
        {
            auto witness = std::find_if(g.residents.begin(), g.residents.end(), [&](const Resident& npc)
                {return npc.villageId == town && npc.body.hp > 0 && VillageAt(npc.body.pos) == town;});
            require(witness != g.residents.end(), "local witness exists");
            g.player.pos = witness->body.pos;
            g.Nearby();
            g.DreamAction('i');
            require(g.Save(save) && loaded.Load(save) && loaded.chapter.stage == g.chapter.stage &&
                loaded.chapter.forwarded == g.chapter.forwarded && loaded.chapter.address == g.chapter.address, "witness survives reload");
        }
        require(g.chapter.stage == Stage::Address && g.chapter.forwarded, "witness provides a vacant address");
        g.player.pos = g.ChapterDestinations().primary;
        g.Nearby();
        require(!g.Blocked(g.player.pos) && g.ChapterInteract(), "letter box at the vacant home");
        g.player.pos = BossSpawn + Vec{0,150};
        g.Nearby();
        g.UpdateChapter(.01f);
        require(g.bossAwake && g.Save(save) && loaded.Load(save) && loaded.boss.pos.x == BossSpawn.x, "twin fight resumes at its arena");
        g.boss.windup = .001f;
        g.boss.aim = g.player.pos;
        g.invulnerable = 0;
        const int twinHp = g.player.hp;
        g.Update(1.f/60);
        require(g.player.hp == twinHp && g.chapter.recovery > 0, "space between paired stamps is safe");
        {
            Game pair = g;
            pair.boss.hp = BossMaxHp/2;
            pair.boss.cooldown = pair.chapter.recovery = 0;
            pair.Update(1.f/60);
            require(pair.chapter.stampStep == 1, "injured twins start a sequence");
            pair.boss.windup = .001f;
            pair.boss.aim.x += 80;
            pair.Update(1.f/60);
            require(pair.chapter.stampStep == 2 && pair.chapter.recovery == 0 && pair.Save(save) &&
                loaded.Load(save) && loaded.chapter.stampStep == 2, "second stamp persists before counter window");
        }
        g.projectiles.push_back({g.boss.pos, {0,-1}, ShotRange, BossMaxHp});
        g.Update(1.f/60);
        require(g.chapter.stage == Stage::Report, "defeating Gemini recovers the second signature");
        g.player.pos = Archive;
        g.Nearby();
        require(g.ChapterInteract() && g.panel == Panel::Ledger, "open registry before resolving case");
        g.Press('2'); g.Release('2');
        require(g.chapter.stage == Stage::Report && g.panel == Panel::Ledger, "contradiction allows another deduction");
        g.Press('1'); g.Release('1');
        require(g.chapter.stage == Stage::Closed, "correctly link both names");
        g.Press(13);
        require(g.panel == Panel::Briefing && g.chapter.hiddenMail && g.chapter.rune == Rune::None, "fresh run after case closes");
        unsigned villagesSeen = 0;
        for (unsigned seed = 0; seed < 32; ++seed)
        {
            Game mail(seed);
            mail.StartLetterChapter();
            mail.chapter.stage = Stage::Replies;
            const int latest = mail.ReplyVillage();
            villagesSeen |= 1u << latest;
            const int old = 3-latest;
            mail.player.pos = VillageCenter(old);
            mail.player.hp = 10;
            const auto& resident = mail.residents[mail.villageRoster[old].front()];
            require(mail.ReadReplyWitness(resident) && mail.player.hp == 40, "older postmark redeems one ration");
            require(mail.ReadReplyWitness(resident) && mail.player.hp == 40, "ration cannot be claimed twice");
        }
        require(villagesSeen == 6, "both postmark assignments occur across seeds");
        const int shopFights = MeasureRoad(Route::Shop);
        const int nightFights = MeasureRoad(Route::Night);
        require(shopFights > nightFights && nightFights >= 1, "branch-specific combat pacing");
        Game supply(42);
        supply.StartLetterChapter();
        supply.Press(13);
        supply.chapter.stage = Stage::Road;
        supply.player.pos = SupplyCache;
        supply.Nearby();
        require(!supply.Blocked(SupplyCache) && supply.ClearPath({350, SupplyCache.y}, SupplyCache),
            "optional clinic accessible across existing road");
        supply.player.hp = 50;
        supply.Press('e');
        supply.Update(1.f / 60);
        require(supply.player.hp == 80 && (supply.chunks.at({0, SupplyRow}).flags & 2),
            "road cache grants one-time recovery");
        std::error_code cleanup;
        std::filesystem::remove(save, cleanup);
        std::cout << "PASS: letter routes, combat, side village, inheritance and save round trips\n";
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
