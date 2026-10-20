#include "stdafx.h"
#include "Monitoring.h"
#include <iomanip>
#include <locale>
#include <sstream>
#include <windows.h>

namespace
{
    std::string Json(const std::wstring& value)
    {
        const int size =
            WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
        std::string utf8(size, '\0');
        if (size)
        {
            WideCharToMultiByte(
                CP_UTF8, 0, value.data(), static_cast<int>(value.size()), utf8.data(), size, nullptr, nullptr);
        }
        std::ostringstream out;
        out << '"';
        for (const unsigned char c : utf8)
        {
            if (c == '"' || c == '\\')
            {
                out << '\\' << c;
            }
            else if (c < 32)
            {
                out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c) << std::dec;
            }
            else
            {
                out << c;
            }
        }
        return out.str() + '"';
    }

    void Incident(std::ostream& out, const WorldIncident& event)
    {
        const char* kinds[] = {"society", "trade", "hunt", "insight", "violence", "death", "rebirth", "rumor", "story",
            "letter", "migration"};
        out << "{\"id\":" << event.id << ",\"world_seconds\":" << event.time << ",\"kind\":\""
            << kinds[static_cast<int>(event.kind)] << "\",\"actor_id\":" << event.actor
            << ",\"target_id\":" << event.target << ",\"village_id\":" << event.village
            << ",\"message\":" << Json(event.message) << '}';
    }
}

void Monitoring::Open(const std::filesystem::path& logs, const std::wstring& session)
{
    snapshot = logs / L"monitor-state.json";
    sessionId = Json(session);
    events.open(logs / (session + L"-events.jsonl"), std::ios::binary);
    events.imbue(std::locale::classic());
}

bool Monitoring::Publish(const Game& game,
    const RenderStats& stats,
    uint64_t frame,
    double frameMs,
    double drawMs,
    double renderAgeMs,
    bool focused)
{
    const auto start = std::chrono::steady_clock::now();
    if (start < next || snapshot.empty())
    {
        return true;
    }
    next = start + std::chrono::milliseconds(500);
    const auto utcMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
            .count();
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(8) << "{\"schema_version\":1,\"session_id\":" << sessionId
        << ",\"sequence\":" << ++sequence << ",\"updated_unix_ms\":" << utcMs
        << ",\"world_seconds\":" << game.societyTime << ",\"seed\":" << game.seed
        << ",\"paused\":" << (game.panel != Panel::None ? "true" : "false")
        << ",\"focused\":" << (focused ? "true" : "false") << ",\"panel\":" << static_cast<int>(game.panel)
        << ",\"ending\":" << game.dreamEnding;
    out << ",\"player\":{\"life\":" << game.player.id << ",\"hp\":" << game.player.hp
        << ",\"max_hp\":" << game.player.maxHp << ",\"level\":" << game.player.level
        << ",\"wealth\":" << game.player.shards << ",\"x\":" << game.player.pos.x << ",\"y\":" << game.player.pos.y
        << ",\"village_id\":" << VillageAt(game.player.pos) << ",\"mood\":" << Json(MoodName(game.player.mood)) << '}';
    size_t alive = 0, mobs = 0, activeMobs = 0, drops = 0;
    for (const auto& entry : game.chunks)
    {
        for (const auto& enemy : entry.second.enemies)
        {
            mobs += enemy.hp > 0;
        }
        drops += entry.second.drops.size();
    }
    for (const auto& cell : game.active)
    {
        for (const auto& enemy : game.chunks.at(cell).enemies)
        {
            activeMobs += enemy.hp > 0;
        }
    }
    out << ",\"npcs\":[";
    for (size_t i = 0; i < game.residents.size(); ++i)
    {
        const auto& npc = game.residents[i];
        alive += npc.body.hp > 0;
        if (i)
        {
            out << ',';
        }
        out << "{\"id\":" << npc.id << ",\"name\":" << Json(npc.name) << ",\"village_id\":" << npc.villageId
            << ",\"current_village_id\":" << VillageAt(npc.body.pos) << ",\"job\":" << Json(JobName(npc.job))
            << ",\"intent\":" << Json(IntentName(npc.intent)) << ",\"hp\":" << npc.body.hp
            << ",\"max_hp\":" << npc.maxHp << ",\"wealth\":" << npc.wealth << ",\"goods\":" << npc.goods
            << ",\"insight\":" << npc.insight << ",\"victories\":" << npc.victories
            << ",\"raid_weight\":" << npc.raidWeight << ",\"hostility_seconds\":" << npc.hostility
            << ",\"timer_seconds\":" << npc.timer << ",\"x\":" << npc.body.pos.x << ",\"y\":" << npc.body.pos.y
            << ",\"rumor\":" << Json(npc.rumor)
            << ",\"home_slot\":" << npc.homeSlot + 1 << ",\"home_x\":" << npc.home.x << ",\"home_y\":" << npc.home.y
            << ",\"destination_village_id\":" << npc.destination << ",\"migration_home_slot\":" << npc.migrationSlot + 1
            << ",\"openness\":" << npc.openness << ",\"known_news\":[";
        bool firstNews = true;
        for (const auto& news : npc.news)
        {
            if (!news.serial)
            {
                continue;
            }
            if (!firstNews)
            {
                out << ',';
            }
            firstNews = false;
            out << "{\"serial\":" << news.serial << ",\"source_village_id\":" << news.source
                << ",\"age_seconds\":" << game.societyTime - news.time << ",\"text\":" << Json(news.text) << '}';
        }
        out << "]}";
    }
    out << "],\"echoes\":[";
    for (size_t i = 0; i < game.echoes.size(); ++i)
    {
        const auto& echo = game.echoes[i];
        if (i)
        {
            out << ',';
        }
        out << "{\"life_id\":" << echo.memory.id << ",\"name\":" << Json(L"전승자 " + std::to_wstring(echo.memory.id))
            << ",\"role\":" << Json(RoleName(echo.role)) << ",\"mood\":" << Json(MoodName(echo.memory.mood))
            << ",\"x\":" << echo.pos.x << ",\"y\":" << echo.pos.y << '}';
    }
    out << "],\"villages\":[";
    for (const auto& village : Villages())
    {
        int population = 0, healthy = 0, injured = 0, hostile = 0, wealth = 0, goods = 0, insight = 0;
        for (const auto& npc : game.residents)
        {
            if (npc.villageId != village.id)
            {
                continue;
            }
            ++population;
            healthy += npc.body.hp > 0;
            injured += npc.body.hp > 0 && npc.body.hp < npc.maxHp / 2;
            hostile += npc.hostility > 0;
            wealth += npc.wealth;
            goods += npc.goods;
            insight += npc.insight;
        }
        const wchar_t* mood = hostile || population != healthy ? L"불안" : injured ? L"회복 중" : L"안온";
        if (village.id)
        {
            out << ',';
        }
        out << "{\"id\":" << village.id << ",\"name\":" << Json(village.name)
            << ",\"atmosphere\":" << Json(village.atmosphere) << ",\"mood\":" << Json(mood)
            << ",\"population\":" << population << ",\"alive\":" << healthy << ",\"injured\":" << injured
            << ",\"hostile\":" << hostile << ",\"wealth\":" << wealth << ",\"goods\":" << goods
            << ",\"insight\":" << insight << ",\"x\":" << village.cell.first * ChunkSize + 320
            << ",\"y\":" << village.cell.second * ChunkSize + 420
            << ",\"homes\":" << HomesPerVillage << ",\"width\":" << ChunkSize * 5 << ",\"depth\":" << ChunkSize * 3 << '}';
    }
    out << "],\"story_npcs\":[{\"id\":\"citizen\",\"name\":" << Json(StoryCitizenName)
        << ",\"status\":" << Json(game.rescued ? L"대피소 구조 완료" : L"구조를 기다리는 중")
        << ",\"x\":135,\"y\":420}],\"total_events\":" << game.societyEvents;
    out << ",\"counts\":{\"residents\":" << game.residents.size() << ",\"alive_residents\":" << alive
        << ",\"reforming\":" << game.residents.size() - alive << ",\"echoes\":" << game.echoes.size()
        << ",\"story_npcs\":1,\"all_npcs\":" << game.residents.size() + game.echoes.size() + 1
        << ",\"generated_mobs\":" << mobs << ",\"active_mobs\":" << activeMobs
        << ",\"bosses\":" << (game.bossAwake && game.boss.hp > 0 ? 1 : 0)
        << ",\"generated_chunks\":" << game.chunks.size() << ",\"active_chunks\":" << game.active.size()
        << ",\"drops\":" << drops << ",\"projectiles\":" << game.projectiles.size()
        << ",\"letters_in_transit\":" << game.letters.size() << '}';
    out << ",\"letters\":[";
    for (size_t i = 0; i < game.letters.size(); ++i)
    {
        const auto& letter = game.letters[i];
        if (i)
        {
            out << ',';
        }
        out << "{\"source_village_id\":" << letter.news.source << ",\"destination_village_id\":" << letter.destination
            << ",\"remaining_seconds\":" << letter.remaining << ",\"text\":" << Json(letter.news.text) << '}';
    }
    out << ']';
    out << ",\"performance\":{\"frame\":" << frame << ",\"frame_ms\":" << frameMs << ",\"fps\":";
    if (frame && renderAgeMs < 1000 && frameMs > 0 && std::isfinite(frameMs))
    {
        out << 1000.0 / frameMs;
    }
    else
    {
        out << "null";
    }
    out << ",\"render_age_ms\":" << renderAgeMs << ",\"cpu_draw_swap_ms\":" << drawMs
        << ",\"previous_monitor_write_ms\":" << previousWriteMs << ",\"draw_calls\":" << stats.DrawCalls()
        << ",\"world\":" << stats.worldCalls << ",\"post\":" << stats.postCalls << ",\"ui\":" << stats.uiCalls
        << ",\"instances\":" << stats.instances << ",\"triangles\":" << stats.triangles
        << ",\"upload_bytes\":" << stats.uploadBytes << ",\"mesh_creates\":" << stats.meshCreates
        << ",\"shadow\":" << stats.shadowCalls << '}';
    out << ",\"events\":[";
    for (size_t i = 0; i < game.incidents.size(); ++i)
    {
        const auto& incident = game.incidents[i];
        if (i)
        {
            out << ',';
        }
        Incident(out, incident);
        if (incident.id > lastEvent && events)
        {
            events << "{\"schema_version\":1,\"session_id\":" << sessionId << ",\"observed_unix_ms\":" << utcMs
                   << ",\"event\":";
            Incident(events, incident);
            events << "}\n";
            lastEvent = incident.id;
        }
    }
    events.flush();
    out << "],\"event_log_ok\":" << (events.good() ? "true" : "false") << '}';
    auto temp = snapshot;
    temp += L".tmp";
    std::ofstream file(temp, std::ios::binary | std::ios::trunc);
    file << out.str();
    file.close();
    const bool written = file.good() && MoveFileExW(temp.c_str(), snapshot.c_str(), MOVEFILE_REPLACE_EXISTING);
    previousWriteMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return written && events.good();
}

void Monitoring::Close()
{
    events.close();
}
