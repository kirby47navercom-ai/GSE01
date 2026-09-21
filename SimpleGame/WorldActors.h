#pragma once
#include "Actor.h"
#include "Game.h"
#include "Renderer.h"

class GroundActor : public Actor
{
public:
    using Actor::Actor;
    uint32_t hash = 0;
    void Draw(SceneContext& context) const override;
};

class BuildingActor : public Actor
{
public:
    using Actor::Actor;
    Obstacle shape{};
    bool sanctuary = false;
    void Draw(SceneContext& context) const override;
};

class CacheActor : public Actor
{
public:
    using Actor::Actor;
    bool taken = false;
    void Draw(SceneContext& context) const override;
};

class DroneActor : public Actor
{
public:
    using Actor::Actor;
    Enemy state;
    void Draw(SceneContext& context) const override;
};

class PlayerActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};

class TerminalActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};

class CitizenActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};

class EchoActor : public Actor
{
public:
    using Actor::Actor;
    Echo state;
    void Draw(SceneContext& context) const override;
};

class DropActor : public Actor
{
public:
    using Actor::Actor;
    Drop state;
    void Draw(SceneContext& context) const override;
};

class BossActor : public Actor
{
public:
    using Actor::Actor;
    Enemy state;
    void Draw(SceneContext& context) const override;
};

class ProjectileActor : public Actor
{
public:
    using Actor::Actor;
    Vec direction;
    void Draw(SceneContext& context) const override;
};

class RingActor : public Actor
{
public:
    using Actor::Actor;
    float radius = 0, width = 2;
    Color color{};
    void Draw(SceneContext& context) const override;
};

class TelegraphActor : public Actor
{
public:
    using Actor::Actor;
    float radius = 76, progress = 0;
    void Draw(SceneContext& context) const override;
};

class SecretActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};

class RainActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};
