#include "stdafx.h"
#include "Actor.h"
#include <utility>

Actor::Actor(std::string actorName) : name(std::move(actorName))
{
}

const std::string& Actor::Name() const
{
    return name;
}

Actor* Actor::Parent() const
{
    return parent;
}

Vec Actor::WorldPosition() const
{
    return parent ? parent->WorldPosition() + position : position;
}

const std::vector<std::unique_ptr<Actor>>& Actor::Children() const
{
    return children;
}

Actor* Actor::FindChild(const std::string& childName) const
{
    for (const auto& child : children)
    {
        if (!child->destroyed && child->name == childName)
        {
            return child.get();
        }
    }
    return nullptr;
}

void Actor::Destroy()
{
    destroyed = true;
}

bool Actor::IsDestroyed() const
{
    return destroyed;
}

void Actor::Update(float)
{
}

void Actor::Draw(SceneContext&) const
{
}
