#pragma once
#include "Actor.h"
#include "Game.h"
#include "Renderer.h"

class AnimatedActor : public Actor
{
public:
    using Actor::Actor;
    CharacterMotion motion;

    void Update(float dt) override
    {
        motion.Update(WorldPosition(), dt);
    }
};

class GroundActor : public Actor
{
public:
    using Actor::Actor;
    uint32_t hash = 0;
    void Draw(SceneContext& context) const override;
};

class ResidentActor : public AnimatedActor
{
public:
    using AnimatedActor::AnimatedActor;
    Resident state;
    void Draw(SceneContext& context) const override;
};

class DreamLandmarkActor : public Actor
{
public:
    using Actor::Actor;
    int kind = 0;
    void Draw(SceneContext& context) const override;
};

class BuildingActor : public Actor
{
public:
    using Actor::Actor;
    Obstacle shape{};
    bool sanctuary = false;
    int homeSlot = -1;
    void Draw(SceneContext& context) const override;
};

class CacheActor : public Actor
{
public:
    using Actor::Actor;
    bool taken = false;
    void Draw(SceneContext& context) const override;
};

class DroneActor : public AnimatedActor
{
public:
    using AnimatedActor::AnimatedActor;
    Enemy state;
    void Draw(SceneContext& context) const override;
};

class PlayerActor : public AnimatedActor
{
public:
    using AnimatedActor::AnimatedActor;
    void Draw(SceneContext& context) const override;
};

class TerminalActor : public Actor
{
public:
    using Actor::Actor;
    bool receiver = false;
    void Draw(SceneContext& context) const override;
};

class CitizenActor : public AnimatedActor
{
public:
    using AnimatedActor::AnimatedActor;
    void Draw(SceneContext& context) const override;
};

class EchoActor : public AnimatedActor
{
public:
    using AnimatedActor::AnimatedActor;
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

class BossActor : public AnimatedActor
{
public:
    using AnimatedActor::AnimatedActor;
    Enemy state;
    void Draw(SceneContext& context) const override;
};

class ProjectileActor : public Actor
{
public:
    using Actor::Actor;
    Vec direction;
    float lastTravel = 0;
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
    int seal = 0;
    bool impact = false;
    void Draw(SceneContext& context) const override;
};

class SecretActor : public Actor
{
public:
    using Actor::Actor;
    bool mailbox = false;
    void Draw(SceneContext& context) const override;
};

class RainActor : public Actor
{
public:
    using Actor::Actor;
    void Draw(SceneContext& context) const override;
};
