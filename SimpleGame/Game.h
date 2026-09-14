#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

struct Vec
{
    float x = 0, y = 0;

    Vec operator+(Vec b) const
    {
        return {x + b.x, y + b.y};
    }

    Vec operator-(Vec b) const
    {
        return {x - b.x, y - b.y};
    }

    Vec operator*(float s) const
    {
        return {x * s, y * s};
    }
};

float Length(Vec v);
Vec Unit(Vec v);
using Cell = std::pair<int, int>;
constexpr float ChunkSize = 640.f;
constexpr float ShotRange = 320.f;
constexpr int MaxLifeLevel = 20;
constexpr int BossMaxHp = 360;
constexpr Vec BossSpawn{1110, 450};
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
    LevelComplete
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
};

struct Enemy
{
    Vec pos;
    int hp = 60;
    float cooldown = 0, windup = 0, flash = 0;
    float respawn = 0;
    Vec aim;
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
};

struct Projectile
{
    Vec pos, direction;
    float remaining = ShotRange;
    int damage = 24;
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
std::array<Obstacle, 2> Buildings(Cell cell, uint32_t seed = 13092026);

class Game
{
public:
    explicit Game(uint32_t worldSeed = 13092026);
    void Update(float dt);
    void Press(unsigned char key);
    void Release(unsigned char key);
    void ClearInput();
    void Interact();
    void Die();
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
    const Enemy* AimTarget() const;
    bool ClearPath(Vec from, Vec to, float padding = 12.f) const;
    float FireInterval() const;
    float PickupRadius() const;
    float MoveSpeed() const;
    void AddExperience(int amount);
    void RefreshStats();
    uint32_t seed = 13092026;
    Life player;
    std::map<Cell, Chunk> chunks;
    std::vector<Cell> active;
    std::vector<Echo> echoes;
    std::vector<Projectile> projectiles;
    Enemy boss;
    bool bossAwake = false;
    bool autoFire = true, levelOneComplete = false;
    unsigned learnedDrops = 0;
    int farmKills = 0;
    float magnetTime = 0;
    Vec shotDirection{1, 0};
    Vec camera{320, 380};
    Panel panel = Panel::Briefing;
    std::array<bool, 256> keys{};
    bool dream = false, secretFound = false, rescued = false, fought = false, exchanged = false;
    int hope = 0, selectedEcho = -1, archivePage = 0, journalPage = 0;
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
