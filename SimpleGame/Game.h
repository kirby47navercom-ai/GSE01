#pragma once
#include "Math.h"
#include "LetterChapter.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

using Cell = std::pair<int, int>;
constexpr int VillageCount = 7;
constexpr int ResidentsPerVillage = 50;
constexpr int ResidentCount = VillageCount * ResidentsPerVillage;
constexpr int HomesPerVillage = 60;
constexpr float BaseWalkSpeed = 205.f;

struct Village
{
    int id;
    const wchar_t* name;
    Cell cell;
    const wchar_t* atmosphere;
};

const std::array<Village, VillageCount>& Villages();
int VillageAt(Vec pos); // -1 outside a village.
Vec VillageCenter(int village);
Vec HomeDoor(int village, int slot, uint32_t seed = 13092026);
int HouseSlot(Cell cell, int building);
inline constexpr wchar_t StoryCitizenName[] = L"오르페";
constexpr float ChunkSize = 640.f;
constexpr float ShotRange = 320.f;
constexpr int MaxLifeLevel = 20;
constexpr int BossMaxHp = 360;
constexpr Vec BossSpawn{4 * ChunkSize + 350, 420};
constexpr float BossWaveRadius = 125.f;
bool IsBossPlaza(Cell cell);
int ExperienceForLevel(int level);
Cell CellAt(Vec p);
uint32_t CellHash(Cell cell, uint32_t seed);

enum class Mood
{
    Calm,
    Hope,
    Anger,
    Fear,
    Wonder
};
enum class Role
{
    Wanderer,
    Guardian,
    Hunter
};
enum class Panel
{
    None,
    Briefing,
    Pause,
    Trade,
    Citizen,
    Echo,
    Archive,
    Death,
    ConfirmDeath,
    ConfirmLoad,
    LevelComplete,
    Letter,
    LetterShop,
    LetterSignal, Ledger
};
const wchar_t* MoodName(Mood mood);
const wchar_t* RoleName(Role role);

struct Life
{
    Vec pos{320, 380}, facing{1, 0};
    int id = 1, hp = 100, maxHp = 100, power = 24, shards = 0;
    int hits = 0, dodges = 0, helped = 0, trades = 0;
    int level = 1, experience = 0, weaponRank = 0, kills = 0;
    float distance = 0;
    Mood mood = Mood::Calm;
};

struct Echo
{
    Life memory;
    Vec pos, origin;
    Role role = Role::Wanderer;
    float cooldown = 0, phase = 0;
    int talks = 0;
    bool met = false;
    LetterChapter::Cause cause = LetterChapter::Cause::Unknown;
    LetterChapter::Rune rune = LetterChapter::Rune::None;
    LetterChapter::Route route = LetterChapter::Route::None;
};

struct Enemy
{
    Vec pos;
    int hp = 60;
    float cooldown = 0, windup = 0, flash = 0;
    float respawn = 0;
    float shieldFlash = 0;
    Vec aim;
    int aimResident = -1; // Resident vector index, or -1 for the player.
    int rank = 0, threat = 0; // 0 ordinary, 1 field boss, 2 undying sovereign.
    int FieldHealth() const { return (60 + 12 * rank) * (threat == 2 ? 16 : threat == 1 ? 4 : 1); }
    int FieldDamage() const { return 18 + rank * 2 + threat * threat * 12; }
};

enum class Vocation
{
    Hunter,
    Raider,
    Merchant,
    Seeker
};
enum class Intent
{
    Rest,
    Travel,
    Hunt,
    Raid,
    Trade,
    Meditate,
    Reform,
    Visit,
    Migrate
};

struct VillageNews
{
    uint64_t serial = 0;
    int source = -1;
    float time = 0;
    int prosperity = 0, safety = 0, knowledge = 0;
    std::wstring text;
};

struct VillageLetter
{
    VillageNews news;
    int destination = -1;
    float remaining = 0;
};

struct Resident
{
    int id = 0;
    int villageId = 0;
    std::wstring name;
    std::wstring rumor;
    Vocation job = Vocation::Hunter;
    Intent intent = Intent::Travel;
    Enemy body;
    int maxHp = 100, wealth = 20, goods = 0, insight = 0, victories = 0;
    int weapon = 0, durability = 0;
    void WearWeapon() { if (durability > 0 && --durability == 0) weapon = 0; }
    float raidWeight = 0, timer = 0, hostility = 0;
    Vec home{320, 420};
    int homeSlot = 0;
    int destination = -1, migrationSlot = -1;
    float decisionTimer = 90, visitTimer = 120;
    float openness = .5f;
    std::array<VillageNews, VillageCount> news{};
};

const wchar_t* JobName(Vocation job);
const wchar_t* IntentName(Intent intent);

struct Council
{
    int vault = 0, research = 0, ballista = 0, siege = 0;
    std::array<int, VillageCount> relations{}; // -1 war, 0 neutral, 1 treaty.
};
const wchar_t* CraftName(int village);

enum class IncidentKind
{
    Society,
    Trade,
    Hunt,
    Insight,
    Violence,
    Death,
    Rebirth,
    Rumor,
    Story,
    Letter,
    Migration
};

struct WorldIncident
{
    uint64_t id = 0;
    float time = 0;
    IncidentKind kind = IncidentKind::Society;
    int actor = 0, target = 0, village = -1;
    std::wstring message;
};

enum class DropKind
{
    Soul,
    Weapon,
    Heal,
    Magnet
};

const wchar_t* DropName(DropKind kind);

struct Drop
{
    Vec pos;
    DropKind kind = DropKind::Soul;
    int amount = 15;
    float remaining = 120;
    uint64_t actorId = 0; // Runtime-only scene identity; assigned lazily, never serialized.
};

struct Projectile
{
    Vec pos, direction;
    float remaining = ShotRange;
    int damage = 24;
    uint64_t actorId = 0;
    float lastTravel = 0;
    bool pierces = false;
    int passedTarget = 0;
};

struct Chunk
{
    Cell cell;
    uint32_t hash = 0;
    unsigned flags = 0;
    std::array<Enemy, 2> enemies;
    std::vector<Drop> drops;
};

struct Obstacle
{
    Vec center;
    float w, d, height;
};

Chunk GenerateChunk(Cell cell, uint32_t seed);
bool IsPristineChunk(const Chunk& chunk, uint32_t seed);
std::array<Obstacle, 4> Buildings(Cell cell, uint32_t seed = 13092026);

class Game
{
public:
    explicit Game(uint32_t worldSeed = 13092026);
    void Update(float dt);
    void Press(unsigned char key);
    void Release(unsigned char key);
    void ClearInput();
    void Interact();
    void RequestLoad();
    void RequestSave();
    bool EvadesHit();
    void Die(LetterChapter::Cause cause = LetterChapter::Cause::Unknown);
    int ReplyVillage() const;
    std::wstring ReplyPostmarks() const;
    bool ReadReplyWitness(const Resident& npc);
    void StartLetterChapter();
    void RestartLetterChapter();
    bool ChapterInteract();
    bool ChooseChapter(int choice);
    void UpdateChapter(float dt);
    bool ChapterAllows(Vec p) const;
    struct Destinations { Vec primary; std::optional<Vec> alternate; };
    Destinations ChapterDestinations() const;
    std::wstring ChapterObjective() const;
    std::wstring ChapterPrompt() const;
    std::wstring ChapterLetter() const;
    LetterChapter::Run chapter;
    void Choose(int choice);
    void Nearby();
    bool Save(const std::filesystem::path& file) const;
    bool Load(const std::filesystem::path& file);
    std::wstring Objective() const;
    std::wstring Prompt() const;
    std::wstring EchoDialogue(const Echo& echo) const;
    void Notice(const std::wstring& text);
    bool Blocked(Vec point) const;
    void Move(Vec& pos, Vec delta);
    const Enemy* AimTarget();
    bool ClearPath(Vec from, Vec to, float padding = 12.f) const;
    float FireInterval() const;
    float PickupRadius() const;
    float MoveSpeed() const;
    void AddExperience(int amount);
    void RefreshStats();
    void RebuildVillageRoster();
    std::array<std::vector<int>, VillageCount> villageRoster;
    void RebuildResidentCells();
    void InitResidents();
    void UpdateResidents(float dt);
    void UpdateVillageSociety(float dt);
    void CouncilSession();
    int Leader(int village) const;
    void RaidVault(Resident& raider, int target);
    std::array<Council, VillageCount> councils{};
    float councilTimer = 60;
    int season = 0, sovereignVillage = -1;
    void PublishVillageNews(int village, const std::wstring& detail = {});
    bool StartMigration(Resident& npc, int destination);
    void MoveResident(Resident& npc, Vec goal, float dt);
    void DreamAction(unsigned char key);
    void HurtResident(Resident& npc, int damage, Resident* attacker = nullptr, bool byPlayer = false);
    const Resident* NearestResident(float radius = 100) const;
    bool InTown(Vec pos) const;
    void WorldEvent(const std::wstring& text,
        IncidentKind kind = IncidentKind::Society,
        int actor = 0,
        int target = 0,
        int village = -1);
    std::vector<WorldIncident> incidents; // Session breadcrumbs, deliberately not save data.
    std::vector<Resident> residents;
    std::map<Cell, std::vector<int>> residentCells;
    int residentQueries = 0, residentCandidates = 0;
    template<class Visit> void VisitNearbyResidents(Vec position, float radius, Visit visit)
    {
        ++residentQueries;
        const Cell lo = CellAt(position - Vec{radius, radius});
        const Cell hi = CellAt(position + Vec{radius, radius});
        for (int y = lo.second; y <= hi.second; ++y)
            for (int x = lo.first; x <= hi.first; ++x)
                if (auto it = residentCells.find({x, y}); it != residentCells.end())
                {
                    residentCandidates += static_cast<int>(it->second.size());
                    for (int index : it->second)
                        visit(residents[index], index);
                }
    }
    std::vector<VillageLetter> letters;
    uint64_t nextNewsSerial = 1;
    float newsTimer = 0, socialTimer = 0;
    std::vector<std::wstring> worldEvents;
    bool pkMode = false;
    bool showSociety = false;
    int cargo = 0, insight = 0, dreamEvidence = 0, dreamEnding = 0;
    float societyTime = 0;
    uint64_t societyEvents = 0;
    uint32_t seed = 13092026;
    uint64_t nextActorId = 1; // Runtime only, independent of the save format.
    Life player;
    std::map<Cell, Chunk> chunks;
    std::vector<Cell> active;
    std::vector<Echo> echoes;
    std::vector<Projectile> projectiles;
    Enemy boss;
    bool bossAwake = false;
    bool BossInRange() const { return bossAwake && Length(boss.pos - player.pos) <= 1000; }
    bool autoFire = true, levelOneComplete = false;
    unsigned learnedDrops = 0;
    int farmKills = 0;
    float magnetTime = 0;
    Vec shotDirection{1, 0};
    Vec camera{320, 380};
    Panel panel = Panel::Briefing;
    Panel beforeLoad = Panel::None;
    Panel beforeArchive = Panel::None;
    std::wstring slotStatus;
    std::array<bool, 256> keys{};
    bool dream = false, secretFound = false, rescued = false, fought = false, exchanged = false;
    std::optional<Vec> deathWaypoint;
    int hope = 0, selectedEcho = -1, archivePage = 0, journalPage = 0;
    int societyPage = 0;
    float clock = 0, attack = 0, attackCooldown = 0, invulnerable = 0, dash = 0, dashCooldown = 0;
    Vec dashDirection{1, 0};
    std::wstring message;
    float messageTime = 0;
    std::filesystem::path savePath;
    std::vector<std::wstring> journal;

private:
    struct Target
    {
        int kind = 0, index = 0;
        Cell cell{0, 0};
        float distance = 85;
    };

    Target Nearest() const;
    void Hit(Enemy& enemy, int damage, bool playerCredit = true);
    void Attack();
    void SpawnDrop(Vec position, DropKind kind, int amount);
    void UpdateProjectiles(float dt);
    void UpdateDrops(float dt);
    void CheckLevelOne();
    void UpdateBoss(float dt);
    float TraceWall(Vec from, Vec to, float padding) const;
};

// Runs only when explicitly launched with --self-test; no OpenGL context is needed.
int RunSelfTests();
int RunFarmingTests();
int RunDreamWorldTests();
int RunLetterChapterTests();
