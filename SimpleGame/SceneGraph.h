#pragma once
#include "Actor.h"
#include <utility>

class SceneGraph
{
public:
    Actor& Root();
    Actor& Attach(Actor& parent, std::unique_ptr<Actor> actor);

    template <typename T, typename... Args> T& Spawn(Actor& parent, Args&&... args)
    {
        auto actor = std::make_unique<T>(std::forward<Args>(args)...);
        T& result = *actor;
        Attach(parent, std::move(actor));
        return result;
    }

    // Reparent preserves world position; cycles and foreign nodes are rejected.
    bool Reparent(Actor& actor, Actor& parent);
    void Update(float dt);
    void CollectDestroyed();
    std::vector<const Actor*> DrawOrder(bool ui) const;
    void Draw(SceneContext& context, bool ui);

private:
    bool Owns(const Actor& actor) const;
    void UpdateBranch(Actor& actor, float dt);
    void Prune(Actor& actor);
    void Gather(const Actor& actor, bool ui, std::vector<const Actor*>& output) const;
    Actor root{"scene"};
    bool traversing = false;
};

int RunSceneGraphTests();
