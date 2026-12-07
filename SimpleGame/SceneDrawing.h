#pragma once
#include "Game.h"
#include "Renderer.h"

struct SceneContext
{
    Game& game;
    Renderer* renderer = nullptr;
    Sprite heroineSprite;
    Sprite nightMailPanel;
    Sprite arrival, archive, console, signal, envelope, evade, reticle, logbook;
    Sprite radar, vitals, threat, radio, postalShop, memoryBook;
    Sprite nightmareSprite;
    std::array<Sprite, 4> residentSprites;
    std::array<Sprite, 2> buildingSprites;
    Sprite fountainSprite, cacheSprite;
    bool useCharacterArt = true;
    bool showPostSettings = false;
    bool screenShake = true; // F7; persisted for motion-sensitive players.
    Vec renderPlayer{}, renderCamera{};
    float interpolation = 1.f;
    bool showDebugStats = false;
    // Refreshed from completed display frames, independent of simulation pause.
    std::vector<std::wstring> debugLines{L"Collecting frame statistics..."};
};

namespace SceneStyle
{
    constexpr Color Ink{.035f, .052f, .082f, 1}, Cyan{.21f, .88f, .91f, 1}, Gold{1.f, .73f, .38f, 1};
    constexpr Color White{.87f, .93f, .97f, 1}, Muted{.49f, .61f, .69f, 1}, Red{.98f, .30f, .40f, 1};
    constexpr Color Green{.41f, .89f, .67f, 1}, Violet{.68f, .52f, .99f, 1};

    Color Alpha(Color c, float a);
    Color Emissive(Color c, float intensity = .4f);
    std::wstring Decimal(float value);
    Color DropColor(DropKind kind);
}

namespace UIStyle
{
    constexpr Color Paper{.94f, .97f, .95f, 1}, Secondary{.73f, .82f, .82f, 1};
    constexpr Color Accent{.99f, .75f, .43f, 1}, Surface{.035f, .093f, .105f, .94f};
    constexpr Color Background{.012f, .034f, .043f, .96f}, Rule{.34f, .59f, .59f, .55f};
    constexpr Color Success{.56f, .77f, .72f, 1}, Danger{.96f, .48f, .47f, 1};
    void Text(Renderer* renderer, float x, float y, const std::wstring& text, int size, Color color, int width);
    void Meter(Renderer* renderer, float x, float y, float width, float ratio, Color color, float height);
    void Nameplate(Renderer* renderer, Point anchor, const std::wstring& name, const std::wstring& detail);
}

// Shared drawing primitives, not object ownership or lifecycle.
class ScenePainter
{
public:
    explicit ScenePainter(SceneContext& context);
    Point Screen(Vec world, float height = 0);
    void Ground(Vec center, float w, float d, Color color, float height = 0);
    void GroundLine(Vec a, Vec b, float width, Color color, float height = 0);
    void Ring(Vec center, float radius, Color color, float width = 2);
    void PanelBox(float x, float y, float w, float h, Color accent);
    void Person(Vec pos,
        Color color,
        float phase,
        Vec facing,
        bool player = false,
        bool inherited = false,
        const Sprite* portrait = nullptr,
        CharacterClip clip = CharacterClip::Idle,
        int appearanceId = 0);

private:
    Game& game;
    Renderer* renderer;
    const Sprite& heroineSprite;
    const std::array<Sprite, 4>& residentSprites;
    const bool& useCharacterArt;
};
