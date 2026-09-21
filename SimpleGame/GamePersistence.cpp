#include "stdafx.h"
#include "Game.h"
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
