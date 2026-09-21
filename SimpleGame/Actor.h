#pragma once
#include "Math.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct SceneContext;
class SceneGraph;
class GameScene;

enum class RenderLayer
{
    Ground,
    GroundEffects,
    World,
    WorldOverlay,
    HUD,
    Modal
};

// A scene node owns its children. Positions are translations in world units (or HUD pixels).
class Actor
{
public:
    explicit Actor(std::string name);
    virtual ~Actor() = default;
    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;
    const std::string& Name() const;
    Actor* Parent() const;
    Vec WorldPosition() const;
    const std::vector<std::unique_ptr<Actor>>& Children() const;
    Actor* FindChild(const std::string& name) const;
    void Destroy();
    bool IsDestroyed() const;
    virtual void Update(float dt);
    virtual void Draw(SceneContext& context) const;

    Vec position;
    bool active = true;
    bool visible = true;
    RenderLayer layer = RenderLayer::World;
    float depthOffset = 0;

private:
    friend class SceneGraph;
    friend class GameScene;
    uint64_t syncGeneration = 0;
    std::string name;
    Actor* parent = nullptr;
    std::vector<std::unique_ptr<Actor>> children;
    bool destroyed = false;
};
