#pragma once
#include "Actor.h"

class MinimapActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};

class HUDActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};

class PanelActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};

class DebugStatsActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};
