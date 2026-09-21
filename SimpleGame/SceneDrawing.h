#pragma once
#include "Game.h"
#include "Renderer.h"

struct SceneContext
{
    Game& game;
    Renderer* renderer = nullptr;
    Sprite heroineSprite;
    bool useCharacterArt = true;
    bool showPostSettings = false;
    bool showDebugStats = true;
    // Refreshed from completed display frames, independent of simulation pause.
    std::vector<std::wstring> debugLines{L"Collecting frame statistics..."};
};

namespace SceneStyle
{
    constexpr Color Ink{.035f, .052f, .082f, 1}, Cyan{.21f, .88f, .91f, 1}, Gold{1.f, .73f, .38f, 1};
    constexpr Color White{.87f, .93f, .97f, 1}, Muted{.49f, .61f, .69f, 1}, Red{.98f, .30f, .40f, 1};
    constexpr Color Green{.41f, .89f, .67f, 1}, Violet{.68f, .52f, .99f, 1};

    Color Alpha(Color c, float a);
    Color Emissive(Color c, float intensity = 4.f);
    std::wstring Decimal(float value);
    Color DropColor(DropKind kind);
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
    void Person(Vec pos, Color color, float phase, Vec facing, bool player = false, bool inherited = false);

private:
    Game& game;
    Renderer* renderer;
    const Sprite& heroineSprite;
    const bool& useCharacterArt;
};
