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
    void InputChanged() { needsSync = true; hasMotion = false; }
    void Draw(float alpha = 1.f);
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
    Vec previousPlayer{}, previousCamera{};
    // Presentation-only feedback derived from gameplay counters; never saved or read by Game.
    float hurt = 0, shake = 0;
    int lastHp = 0, lastHits = 0, lastKills = 0, lastLife = 0;
    bool hasMotion = false;
    bool needsSync = false;
};
