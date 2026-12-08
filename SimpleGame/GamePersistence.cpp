#include "stdafx.h"
#include "Game.h"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <stdexcept>
#include <utility>
#include <windows.h>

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

    void WriteNews(std::ostream& out, const VillageNews& news)
    {
        out << news.serial << ' ' << news.source << ' ' << news.time << ' ' << news.prosperity << ' '
            << news.safety << ' ' << news.knowledge << ' ' << std::quoted(Utf8(news.text)) << '\n';
    }

    bool ReadNews(std::istream& in, VillageNews& news, float now)
    {
        std::string text;
        if (!(in >> news.serial >> news.source >> news.time >> news.prosperity >> news.safety >> news.knowledge
                >> std::quoted(text)) || text.size() > 4096 || !std::isfinite(news.time) || news.time < 0
            || news.time > now || news.prosperity < 0 || news.prosperity > 100 || news.safety < 0 || news.safety > 100
            || news.knowledge < 0 || news.knowledge > 100
            || (news.serial ? news.source < 0 || news.source >= VillageCount : news.source != -1))
        {
            return false;
        }
        news.text = Wide(text);
        return true;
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
        if (!ValidVec(p.pos) || !ValidVec(p.facing) || p.id < 1 || p.id > 1000000000 || p.hp < 0 || p.hp > p.maxHp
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
    if (file.empty() || echoes.size() > 4096 || residents.size() != ResidentCount)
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
    out << "PROJECT13_SAVE " << (chapter.enabled ? 15 : 14) << '\n'
        << seed << ' ' << hope << ' ' << dream << ' ' << secretFound << ' ' << rescued << ' ' << fought << ' '
        << exchanged << '\n';
    out << autoFire << ' ' << levelOneComplete << ' ' << bossAwake << ' ' << farmKills << ' ' << learnedDrops << ' '
        << magnetTime << ' ' << boss.hp << '\n';
    WriteLife(out, player);
    const auto keepChunk = [&](const auto& entry)
    {
        return chapter.enabled || entry.first == Cell{0,0} || !IsPristineChunk(entry.second, seed);
    };
    const auto savedChunks = std::count_if(chunks.begin(), chunks.end(), keepChunk);
    if (savedChunks > 65536) return false;
    out << savedChunks << '\n';
    for (const auto& entry : chunks)
    {
        if (!keepChunk(entry)) continue;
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
    out << "DREAM_WORLD " << societyTime << ' ' << pkMode << ' ' << cargo << ' ' << insight << ' ' << dreamEvidence
        << ' ' << dreamEnding << ' ' << residents.size() << '\n';
    for (const auto& npc : residents)
    {
        out << npc.id << ' ' << static_cast<int>(npc.job) << ' ' << static_cast<int>(npc.intent) << ' '
            << npc.body.pos.x << ' ' << npc.body.pos.y << ' ' << npc.body.hp << ' ' << npc.maxHp << ' ' << npc.wealth
            << ' ' << npc.goods << ' ' << npc.insight << ' ' << npc.victories << ' ' << npc.raidWeight << ' '
            << npc.timer << ' ' << npc.hostility << '\n';
        out << npc.villageId << ' ' << npc.homeSlot << ' ' << npc.destination << ' ' << npc.migrationSlot << ' '
            << npc.decisionTimer << ' ' << npc.visitTimer << ' ' << npc.openness << ' '
            << std::quoted(Utf8(npc.rumor)) << '\n';
        for (const auto& news : npc.news)
        {
            WriteNews(out, news);
        }
    }
    out << "VILLAGE_MAIL " << nextNewsSerial << ' ' << newsTimer << ' ' << socialTimer << ' ' << letters.size() << '\n';
    for (const auto& letter : letters)
    {
        out << letter.destination << ' ' << letter.remaining << '\n';
        WriteNews(out, letter.news);
    }
    if (chapter.enabled)
    {
        out << "LETTER_RUN " << static_cast<int>(chapter.stage) << ' ' << static_cast<int>(chapter.route) << ' '
            << static_cast<int>(chapter.rune) << ' ' << chapter.runeReady << ' ' << chapter.hiddenMail << ' '
            << chapter.postboxClue << ' ' << chapter.heardSignals << ' '
            << (panel == Panel::Death || (panel == Panel::ConfirmLoad && beforeLoad == Panel::Death)) << '\n';
        for (const auto& echo : echoes)
        {
            out << static_cast<int>(echo.cause) << ' ' << static_cast<int>(echo.rune) << ' '
                << static_cast<int>(echo.route) << '\n';
        }
        out << "SENTINEL " << boss.aim.x << ' ' << boss.aim.y << ' ' << (std::max)(0.f, boss.windup)
            << ' ' << boss.cooldown << ' ' << chapter.recovery << ' ' << invulnerable << ' '
            << dash << ' ' << dashCooldown << ' ' << dashDirection.x << ' ' << dashDirection.y << '\n';
        out << "BRIEFING " << (chapter.stage == LetterChapter::Stage::Letter &&
            (panel == Panel::Briefing || (panel == Panel::ConfirmLoad && beforeLoad == Panel::Briefing)))
            << '\n';
        out << "REPLIES " << chapter.address << ' ' << chapter.forwarded << '\n';
    }
    out << "COMBAT " << attack << ' ' << attackCooldown << ' ' << shotDirection.x << ' ' << shotDirection.y
        << ' ' << projectiles.size() << '\n';
    for (const auto& shot : projectiles)
        out << shot.pos.x << ' ' << shot.pos.y << ' ' << shot.direction.x << ' ' << shot.direction.y
            << ' ' << shot.remaining << ' ' << shot.damage << '\n';
    if (chapter.enabled)
    {
        out << "STAMP " << chapter.stampStep << '\n';
        out << "PRECISION " << chapter.preciseRune << '\n';
        for (const auto& shot : projectiles) out << shot.pierces << ' ' << shot.passedTarget << '\n';
    }
    out << "COUNCIL " << season << ' ' << councilTimer << ' ' << sovereignVillage << '\n';
    for (int v = 0; v < VillageCount; ++v)
    {
        const auto& town = councils[v];
        out << "TOWN " << town.vault << ' ' << town.research << ' ' << town.ballista << ' ' << town.siege;
        for (int other = v + 1; other < VillageCount; ++other) out << ' ' << town.relations[other];
        out << '\n';
    }
    for (const auto& npc : residents)
        if (npc.weapon || npc.durability) out << "GEAR " << npc.id << ' ' << npc.weapon << ' ' << npc.durability << '\n';
    for (const auto& [cell, chunk] : chunks)
        for (size_t i = 0; i < chunk.enemies.size(); ++i)
        {
            const auto& e = chunk.enemies[i];
            if (e.rank || e.threat)
                out << "FIELD " << cell.first << ' ' << cell.second << ' ' << i << ' ' << e.rank << ' ' << e.threat << '\n';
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
        if (!(in >> magic >> version) || magic != "PROJECT13_SAVE" || (version < 2 || version > 15))
        {
            return false;
        }
        const bool hasCouncil = version >= 14;
        if (hasCouncil) version = version == 15 ? 13 : 10;
        Game next;
        next.chunks.clear();
        next.journal.clear();
        if (!(in >> next.seed >> next.hope >> next.dream >> next.secretFound >> next.rescued >> next.fought
                >> next.exchanged)
            || next.hope < 0 || next.hope > 4)
        {
            return false;
        }
        next.InitResidents(); // Home footprints and personal traits use the loaded world seed.
        if (!(in >> next.autoFire >> next.levelOneComplete >> next.bossAwake >> next.farmKills >> next.learnedDrops
                >> next.magnetTime >> next.boss.hp)
            || next.farmKills < 0 || next.farmKills > 1000000 || next.learnedDrops > 15
            || !std::isfinite(next.magnetTime) || next.magnetTime < 0 || next.magnetTime > 12 || next.boss.hp < 0
            || next.boss.hp > BossMaxHp || (next.levelOneComplete && next.bossAwake && version < 11)
            || (next.bossAwake != (next.boss.hp > 0)) || !ReadLife(in, next.player) || next.player.hp <= 0
            || (version >= 5 && next.Blocked(next.player.pos)))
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
                if (!(in >> e.pos.x >> e.pos.y >> e.hp >> e.respawn) || !ValidVec(e.pos) || e.hp < 0 || e.hp > (hasCouncil ? 8640 : 60)
                    || !std::isfinite(e.respawn) || e.respawn < 0 || e.respawn > 18
                    || (version >= 5 && next.Blocked(e.pos)))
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
                    || (version >= 5 && next.Blocked(drop.pos)) || kind < 0 || kind > 3 || drop.amount < 1 || drop.amount > 100
                    || !std::isfinite(drop.remaining) || drop.remaining <= 0 || drop.remaining > 120)
                {
                    return false;
                }
                drop.kind = static_cast<DropKind>(kind);
                c.drops.push_back(drop);
            }
            next.chunks.emplace(cell, c);
        }
        if (!next.chunks.count({0, 0}) || !(in >> count) || count > LetterChapter::ArchiveLimit
            || (version < 6 && next.player.id != static_cast<int>(count) + 1)
            || (version >= 6 && next.player.id < static_cast<int>(count) + 1))
        {
            return false;
        }
        for (size_t i = 0; i < count; ++i)
        {
            Echo e;
            int role = 0;
            if (!ReadLife(in, e.memory)
                || e.memory.id
                       != (version >= 6 ? next.player.id - static_cast<int>(count - i) : static_cast<int>(i) + 1)
                || !(in >> e.pos.x >> e.pos.y >> e.origin.x >> e.origin.y >> role >> e.talks >> e.met)
                || !ValidVec(e.pos) || !ValidVec(e.origin)
                || (version >= 5 && (next.Blocked(e.pos) || next.Blocked(e.origin))) || role < 0 || role > 2
                || e.talks < 0 || e.talks > 1000000)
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
        if (version >= 3)
        {
            if (!(in >> magic >> next.societyTime >> next.pkMode >> next.cargo >> next.insight >> next.dreamEvidence
                    >> next.dreamEnding >> count)
                || magic != "DREAM_WORLD" || count != (version == 3 ? 12 : version == 4 ? 72 : ResidentCount)
                || !std::isfinite(next.societyTime) || next.societyTime < 0 || next.societyTime > 1.e9f
                || next.cargo < 0 || next.cargo > 100 || next.insight < 0 || next.insight > 3 || next.dreamEvidence < 0
                || next.dreamEvidence > 7 || next.dreamEnding < 0 || next.dreamEnding > 2
                || (next.dreamEnding && next.dreamEvidence != 7))
            {
                return false;
            }
            for (size_t i = 0; i < count; ++i)
            {
                auto& npc = next.residents[i];
                int job = 0, intent = 0;
                if (!(in >> npc.id >> job >> intent >> npc.body.pos.x >> npc.body.pos.y >> npc.body.hp >> npc.maxHp
                        >> npc.wealth >> npc.goods >> npc.insight >> npc.victories >> npc.raidWeight >> npc.timer
                        >> npc.hostility)
                    || npc.id != static_cast<int>(i) + 1 || job < 0 || job > 3 || intent < 0 || intent > (version >= 5 ? 8 : 6)
                    || !ValidVec(npc.body.pos) || (version >= 5 && next.Blocked(npc.body.pos)) || npc.body.hp < 0
                    || npc.body.hp > npc.maxHp || npc.maxHp < 100 || npc.maxHp > 180 || npc.wealth < 0
                    || npc.wealth > 1000000 || npc.goods < 0 || npc.goods > 100 || npc.insight < 0
                    || npc.insight > 1000003 || npc.victories < 0 || npc.victories > 1000000
                    || !std::isfinite(npc.raidWeight) || npc.raidWeight < 0 || npc.raidWeight > 1
                    || !std::isfinite(npc.timer) || npc.timer < 0 || npc.timer > 25 || !std::isfinite(npc.hostility)
                    || npc.hostility < 0 || npc.hostility > 15)
                {
                    return false;
                }
                npc.job = static_cast<Vocation>(job);
                npc.intent = static_cast<Intent>(intent);
                if (version >= 5)
                {
                    std::string rumor;
                    if (!(in >> npc.villageId >> npc.homeSlot >> npc.destination >> npc.migrationSlot
                            >> npc.decisionTimer >> npc.visitTimer >> npc.openness >> std::quoted(rumor))
                        || npc.villageId < 0 || npc.villageId >= VillageCount || npc.homeSlot < 0 || npc.homeSlot >= HomesPerVillage
                        || npc.destination < -1 || npc.destination >= VillageCount || npc.migrationSlot < -1
                        || npc.migrationSlot >= HomesPerVillage || (npc.migrationSlot >= 0 && (npc.destination < 0 || npc.destination == npc.villageId))
                        || !std::isfinite(npc.decisionTimer) || npc.decisionTimer < 0 || npc.decisionTimer > 300
                        || !std::isfinite(npc.visitTimer) || npc.visitTimer < 0 || npc.visitTimer > 300
                        || !std::isfinite(npc.openness) || npc.openness < 0 || npc.openness > 1 || rumor.size() > 4096)
                    {
                        return false;
                    }
                    npc.home = HomeDoor(npc.villageId, npc.homeSlot, next.seed);
                    npc.rumor = Wide(rumor);
                    for (int source = 0; source < VillageCount; ++source)
                    {
                        if (!ReadNews(in, npc.news[source], next.societyTime)
                            || (npc.news[source].serial && npc.news[source].source != source))
                        {
                            return false;
                        }
                    }
                }
                else if (i >= 12)
                {
                    const Cell oldCells[] = {{0, 0}, {2, 0}, {-2, 0}, {0, 2}, {2, 2}, {-2, 2}};
                    const Cell old = oldCells[i / 12], current = Villages()[npc.villageId].cell;
                    npc.body.pos = npc.body.pos + Vec{(current.first - old.first) * ChunkSize, (current.second - old.second) * ChunkSize};
                    if (!ValidVec(npc.body.pos))
                    {
                        npc.body.pos = npc.home;
                    }
                }
            }
        }
        if (version >= 5)
        {
            if (!(in >> magic >> next.nextNewsSerial >> next.newsTimer >> next.socialTimer >> count)
                || magic != "VILLAGE_MAIL" || !next.nextNewsSerial || !std::isfinite(next.newsTimer)
                || next.newsTimer < 0 || next.newsTimer > 60 || !std::isfinite(next.socialTimer)
                || next.socialTimer < 0 || next.socialTimer > 5 || count > 42)
            {
                return false;
            }
            std::array<std::array<bool, HomesPerVillage>, VillageCount> occupied{};
            for (const auto& npc : next.residents)
            {
                if (occupied[npc.villageId][npc.homeSlot])
                {
                    return false;
                }
                occupied[npc.villageId][npc.homeSlot] = true;
                for (const auto& news : npc.news)
                {
                    if (news.serial >= next.nextNewsSerial)
                    {
                        return false;
                    }
                }
            }
            for (const auto& npc : next.residents)
            {
                if (npc.migrationSlot >= 0)
                {
                    if (occupied[npc.destination][npc.migrationSlot])
                    {
                        return false;
                    }
                    occupied[npc.destination][npc.migrationSlot] = true;
                }
            }
            for (size_t i = 0; i < count; ++i)
            {
                VillageLetter letter;
                if (!(in >> letter.destination >> letter.remaining) || letter.destination < 0 || letter.destination >= VillageCount
                    || !std::isfinite(letter.remaining) || letter.remaining <= 0 || letter.remaining > 2000
                    || !ReadNews(in, letter.news, next.societyTime) || !letter.news.serial
                    || letter.news.serial >= next.nextNewsSerial || letter.destination == letter.news.source)
                {
                    return false;
                }
                next.letters.push_back(letter);
            }
        }
        bool showDeath = false;
        if (version >= 6 && version != 10)
        {
            using namespace LetterChapter;
            int stage = 0, route = 0, rune = 0;
            if (!(in >> magic >> stage >> route >> rune >> next.chapter.runeReady >> next.chapter.hiddenMail
                    >> next.chapter.postboxClue >> next.chapter.heardSignals >> showDeath)
                || magic != "LETTER_RUN" || stage < 0 || stage > (version >= 11 ? static_cast<int>(Stage::Closed) : 4) || route < 0 || route > 2 || rune != route
                || ((stage < 2) != (route == 0)) || (next.chapter.runeReady && !rune) || (next.bossAwake && stage != 2 && stage != static_cast<int>(Stage::Twins))
                || (next.levelOneComplete != (stage >= 4)) || next.chapter.heardSignals < 0
                || next.chapter.heardSignals > 3 || (stage < 2 && next.chapter.heardSignals != 0)
                || (next.chapter.hiddenMail && !next.chapter.postboxClue)
                || (showDeath && (next.echoes.empty() || stage != 0)))
            {
                return false;
            }
            next.chapter.enabled = true;
            next.chapter.stage = static_cast<Stage>(stage);
            next.chapter.route = static_cast<Route>(route);
            next.chapter.rune = static_cast<Rune>(rune);
            next.boss.pos = next.chapter.stage == Stage::Twins ? BossSpawn : Sentinel;
            if (!next.ChapterAllows(next.player.pos))
            {
                return false;
            }
            for (const auto& entry : next.chunks)
            {
                if (!ContainsCell(entry.first.first, entry.first.second))
                {
                    return false;
                }
            }
            for (auto& echo : next.echoes)
            {
                int cause = 0;
                if (!(in >> cause >> rune >> route) || cause < 0 || cause > (version >= 11 ? static_cast<int>(Cause::Gemini) : 4) || route < 0 || route > 2 || rune != route
                    || !next.ChapterAllows(echo.memory.pos) || echo.memory.hp != 0)
                {
                    return false;
                }
                echo.cause = static_cast<Cause>(cause);
                echo.rune = static_cast<Rune>(rune);
                echo.route = static_cast<Route>(route);
            }
        }
        next.invulnerable = 2;
        next.boss.cooldown = 2;
        if (version >= 7 && version != 10)
        {
            auto& b = next.boss;
            const auto timer = [](float value, float limit) { return std::isfinite(value) && value >= 0 && value <= limit; };
            if (!(in >> magic >> b.aim.x >> b.aim.y >> b.windup >> b.cooldown >> next.chapter.recovery
                    >> next.invulnerable >> next.dash >> next.dashCooldown >> next.dashDirection.x >> next.dashDirection.y)
                || magic != "SENTINEL" || !ValidVec(b.aim) || !ValidVec(next.dashDirection)
                || Length(next.dashDirection) > 1.01f || !timer(b.windup, 1.1f) || !timer(b.cooldown, 2)
                || !timer(next.chapter.recovery, 2) || !timer(next.invulnerable, 2)
                || !timer(next.dash, .18f) || !timer(next.dashCooldown, 1.1f))
                return false;
        }
        // Earlier slots recorded the letter stage only. Resume those runs in the world.
        bool showBriefing = false;
        if (version >= 8 && version != 10 && (!(in >> magic >> showBriefing) || magic != "BRIEFING"
                || (showBriefing && (showDeath || next.chapter.stage != LetterChapter::Stage::Letter))))
            return false;
        if (version >= 11)
        {
            if (!(in >> magic >> next.chapter.address >> next.chapter.forwarded) || magic != "REPLIES"
                || next.chapter.address < -1 || next.chapter.address >= HomesPerVillage
                || ((next.chapter.stage >= LetterChapter::Stage::Address) != (next.chapter.address >= 0))
                || (next.chapter.forwarded && next.chapter.stage < LetterChapter::Stage::Replies)) return false;
        }
        if (version >= 9)
        {
            size_t shots;
            if (!(in >> magic >> next.attack >> next.attackCooldown >> next.shotDirection.x >> next.shotDirection.y >> shots)
                || magic != "COMBAT" || shots > 64 || !ValidVec(next.shotDirection) || Length(next.shotDirection) > 1.01f
                || !std::isfinite(next.attack) || next.attack < 0 || next.attack > .12f
                || !std::isfinite(next.attackCooldown) || next.attackCooldown < 0 || next.attackCooldown > 2) return false;
            for (size_t i = 0; i < shots; ++i)
            {
                Projectile shot;
                if (!(in >> shot.pos.x >> shot.pos.y >> shot.direction.x >> shot.direction.y >> shot.remaining >> shot.damage)
                    || !ValidVec(shot.pos) || !ValidVec(shot.direction) || std::abs(Length(shot.direction)-1.f) > .01f
                    || !std::isfinite(shot.remaining) || shot.remaining <= 0 || shot.remaining > ShotRange * 1.5f
                    || shot.damage < 1 || shot.damage > 148) return false;
                next.projectiles.push_back(shot);
            }
        }
        if (version >= 13 && (!(in >> magic >> next.chapter.stampStep) || magic != "STAMP"
            || next.chapter.stampStep < 0 || next.chapter.stampStep > 2 || (next.chapter.stampStep &&
                (!next.bossAwake || next.chapter.stage != LetterChapter::Stage::Twins || next.boss.windup <= 0)))) return false;
        if (version >= 12)
        {
            if (!(in >> magic >> next.chapter.preciseRune) || magic != "PRECISION" ||
                (next.chapter.preciseRune && !next.chapter.runeReady)) return false;
            for (auto& shot : next.projectiles)
                if (!(in >> shot.pierces >> shot.passedTarget) || shot.passedTarget < 0 ||
                    (shot.pierces && shot.passedTarget) || ((shot.pierces || shot.passedTarget) &&
                    next.chapter.rune != LetterChapter::Rune::Return)) return false;
        }
        if (!(in >> magic)) return false;
        if (hasCouncil)
        {
            if (magic != "COUNCIL" || !(in >> next.season >> next.councilTimer >> next.sovereignVillage)
                || next.season < 0 || next.season > 1000000 || !std::isfinite(next.councilTimer)
                || next.councilTimer < 0 || next.councilTimer > 60 || next.sovereignVillage < -1
                || next.sovereignVillage >= VillageCount) return false;
            for (int v = 0; v < VillageCount; ++v)
            {
                auto& t = next.councils[v];
                if (!(in >> magic >> t.vault >> t.research >> t.ballista >> t.siege) || magic != "TOWN"
                    || t.vault < 0 || t.vault > 1000000 || t.research < 0 || t.research > 12
                    || t.ballista < 0 || t.ballista > 4 || t.siege < 0 || t.siege > 4) return false;
                for (int j = v + 1; j < VillageCount; ++j)
                {
                    int& relation = t.relations[j];
                    if (!(in >> relation) || relation < -1 || relation > 1) return false;
                    next.councils[j].relations[v] = relation;
                }
            }
            int sovereign = -1;
            while (in >> magic && magic != "END")
            {
                if (magic == "GEAR")
                {
                    int id, weapon, durability;
                    if (!(in >> id >> weapon >> durability) || id < 1 || id > ResidentCount ||
                        weapon < 1 || weapon > 12 || durability < 1 || durability > 60) return false;
                    auto& npc = next.residents[id - 1];
                    if (npc.weapon) return false;
                    npc.weapon = weapon;
                    npc.durability = durability;
                }
                else if (magic == "FIELD")
                {
                    Cell cell;
                    int slot, rank, threat;
                    if (!(in >> cell.first >> cell.second >> slot >> rank >> threat) || slot < 0 || slot > 1
                        || rank < 0 || rank > 40 || threat < 0 || threat > 2 || (!rank && !threat)) return false;
                    auto it = next.chunks.find(cell);
                    if (it == next.chunks.end()) return false;
                    auto& e = it->second.enemies[slot];
                    if (e.rank || e.threat || (threat && !e.hp)) return false;
                    e.rank = rank;
                    e.threat = threat;
                    if (threat == 2)
                    {
                        if (sovereign >= 0 || next.sovereignVillage < 0 || slot != 1) return false;
                        sovereign = next.sovereignVillage;
                        Cell expected = Villages()[sovereign].cell;
                        expected.first += 3;
                        if (expected != cell) return false;
                    }
                }
                else return false;
            }
            if (sovereign != next.sovereignVillage) return false;
            for (const auto& entry : next.chunks)
                for (const auto& e : entry.second.enemies)
                    if (e.hp > e.FieldHealth()) return false;
        }
        if (!in || magic != "END")
        {
            return false;
        }
        if (version < 5)
        {
            // Added homes must not invalidate old positions or delete old monsters and loot.
            const auto relocate = [&](Vec& pos)
            {
                if (next.Blocked(pos))
                {
                    const Cell cell = CellAt(pos);
                    pos = {cell.first * ChunkSize + 350, cell.second * ChunkSize + 420};
                }
            };
            relocate(next.player.pos);
            for (auto& echo : next.echoes)
            {
                relocate(echo.pos);
                relocate(echo.origin);
            }
            for (auto& npc : next.residents)
            {
                relocate(npc.body.pos);
            }
            // Preserve older roaming monsters, but move them off newly designated safe village roads.
            for (auto& entry : next.chunks)
            {
                for (auto& enemy : entry.second.enemies)
                {
                    relocate(enemy.pos);
                    if (enemy.hp > 0 && next.InTown(enemy.pos))
                    {
                        const Cell townCell = Villages()[VillageAt(enemy.pos)].cell;
                        enemy.pos = {townCell.first * ChunkSize + 2100, townCell.second * ChunkSize + 420};
                    }
                }
                for (auto& drop : entry.second.drops)
                {
                    relocate(drop.pos);
                }
            }
            for (size_t i = version == 4 ? 72 : version == 3 ? 12 : 0; i < next.residents.size(); ++i)
            {
                auto& npc = next.residents[i];
                if (next.dreamEnding == 1)
                {
                    npc.raidWeight *= .5f;
                }
                if (next.dreamEnding == 2)
                {
                    npc.insight += 3;
                }
            }
        }
        in >> std::ws;
        if (!in.eof() || next.Blocked(next.player.pos))
        {
            return false;
        }
        next.camera = next.player.pos;
        next.panel = Panel::None;
        if (next.chapter.enabled)
        {
            if (!next.echoes.empty())
            {
                next.selectedEcho = static_cast<int>(next.echoes.size()) - 1;
                next.archivePage = next.selectedEcho / 4;
            }
            if (showDeath)
            {
                next.panel = Panel::Death;
            }
            else if (next.chapter.stage == LetterChapter::Stage::Complete || next.chapter.stage == LetterChapter::Stage::Closed)
            {
                next.panel = Panel::LevelComplete;
            }
            else if (showBriefing)
            {
                next.panel = Panel::Briefing;
            }
        }
        next.savePath = savePath;
        next.RebuildVillageRoster();
        next.RebuildResidentCells();
        next.Nearby();
        next.WorldEvent(L"세계 저장 불러오기 / 사건 기록은 새 구간부터 수집", IncidentKind::Story);
        next.Notice(
            next.chapter.enabled ? next.ChapterObjective() : L"레벨 1 / 성장·드랍·보스·세계·유산 기록을 불러왔습니다.");
        *this = std::move(next);
        return true;
    }
    catch (const std::exception&)
    {
        return false;
    }
}
