#pragma once
#include "SceneDrawing.h"
#include "SceneGraph.h"
#include <stdexcept>

// Connects saveable gameplay state to retained, typed scene actors without storing model pointers.
class GameScene
{
public:
    explicit GameScene(SceneContext& context);
    void Update(float dt);
    void Sync();
    void InputChanged() { needsSync = true; }
    void Draw();
    SceneGraph& Graph();

private:
    template <typename T> T& Keep(Actor& parent, const std::string& name)
    {
        Actor* existing = parent.FindChild(name);
        T* actor = existing ? dynamic_cast<T*>(existing) : &graph.Spawn<T>(parent, name);
        if (!actor)
        {
            throw std::logic_error("Scene actor name reused with a different type");
        }
        actor->syncGeneration = syncGeneration;
        return *actor;
    }

    void RemoveMissing(Actor& parent);
    std::string RuntimeName(const char* prefix, uint64_t& id);
    SceneContext& context;
    SceneGraph graph;
    Actor* world;
    Actor* ui;
    uint64_t syncGeneration = 0;
    bool needsSync = false;
};
