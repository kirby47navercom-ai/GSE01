#include "stdafx.h"
#include "SceneGraph.h"
#include "SceneDrawing.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

Actor& SceneGraph::Root()
{
    return root;
}

bool SceneGraph::Owns(const Actor& actor) const
{
    const Actor* node = &actor;
    while (node->parent)
    {
        node = node->parent;
    }
    return node == &root;
}

Actor& SceneGraph::Attach(Actor& parent, std::unique_ptr<Actor> actor)
{
    if (traversing || !Owns(parent) || parent.destroyed || !actor || actor->parent || actor->destroyed
        || parent.FindChild(actor->name))
    {
        throw std::logic_error("Invalid scene attachment or mutation during traversal");
    }
    actor->parent = &parent;
    parent.children.push_back(std::move(actor));
    return *parent.children.back();
}

bool SceneGraph::Reparent(Actor& actor, Actor& parent)
{
    if (traversing || &actor == &root || !Owns(actor) || !Owns(parent) || actor.destroyed || parent.destroyed)
    {
        return false;
    }
    for (const Actor* node = &parent; node; node = node->parent)
    {
        if (node == &actor)
        {
            return false;
        }
    }
    if (actor.parent == &parent)
    {
        return true;
    }
    if (parent.FindChild(actor.name))
    {
        return false;
    }
    const Vec world = actor.WorldPosition();
    auto& siblings = actor.parent->children;
    const auto found = std::find_if(siblings.begin(),
        siblings.end(),
        [&](const auto& entry)
        {
            return entry.get() == &actor;
        });
    parent.children.reserve(parent.children.size() + 1);
    auto owned = std::move(*found);
    siblings.erase(found);
    actor.parent = &parent;
    actor.position = world - parent.WorldPosition();
    parent.children.push_back(std::move(owned));
    return true;
}

void SceneGraph::UpdateBranch(Actor& actor, float dt)
{
    if (!actor.active || actor.destroyed)
    {
        return;
    }
    actor.Update(dt);
    if (!actor.active || actor.destroyed)
    {
        return;
    }
    for (auto& child : actor.children)
    {
        UpdateBranch(*child, dt);
        if (!actor.active || actor.destroyed)
        {
            break;
        }
    }
}

void SceneGraph::Update(float dt)
{
    if (traversing || !std::isfinite(dt) || dt < 0)
    {
        throw std::logic_error("Invalid scene update");
    }
    traversing = true;
    try
    {
        UpdateBranch(root, dt);
    }
    catch (...)
    {
        traversing = false;
        throw;
    }
    traversing = false;
    CollectDestroyed();
}

void SceneGraph::Prune(Actor& actor)
{
    auto& children = actor.children;
    children.erase(std::remove_if(children.begin(),
                       children.end(),
                       [](const auto& child)
                       {
                           return child->destroyed;
                       }),
        children.end());
    for (auto& child : children)
    {
        Prune(*child);
    }
}

void SceneGraph::CollectDestroyed()
{
    if (traversing)
    {
        throw std::logic_error("Cannot delete scene nodes during traversal");
    }
    Prune(root);
}

void SceneGraph::Gather(const Actor& actor, bool ui, std::vector<const Actor*>& output) const
{
    if (!actor.visible || actor.destroyed)
    {
        return;
    }
    if (&actor != &root && (actor.layer >= RenderLayer::HUD) == ui)
    {
        output.push_back(&actor);
    }
    for (const auto& child : actor.children)
    {
        Gather(*child, ui, output);
    }
}

std::vector<const Actor*> SceneGraph::DrawOrder(bool ui) const
{
    std::vector<const Actor*> order;
    Gather(root, ui, order);
    std::stable_sort(order.begin(),
        order.end(),
        [](const Actor* a, const Actor* b)
        {
            if (a->layer != b->layer)
            {
                return a->layer < b->layer;
            }
            const float ay = a->depthOffset + (a->layer == RenderLayer::World ? a->WorldPosition().y : 0);
            const float by = b->depthOffset + (b->layer == RenderLayer::World ? b->WorldPosition().y : 0);
            return ay < by;
        });
    return order;
}

void SceneGraph::Draw(SceneContext& context, bool ui)
{
    if (traversing || !context.renderer)
    {
        throw std::logic_error("Invalid scene draw");
    }
    const auto order = DrawOrder(ui);
    traversing = true;
    try
    {
        for (const Actor* actor : order)
        {
            bool visible = true;
            for (const Actor* ancestor = actor; ancestor; ancestor = ancestor->Parent())
            {
                if (!ancestor->visible || ancestor->IsDestroyed())
                {
                    visible = false;
                    break;
                }
            }
            if (!visible)
            {
                continue;
            }
            const Vec origin = ui ? actor->WorldPosition() : Vec{};
            context.renderer->SetOrigin({origin.x, origin.y});
            actor->Draw(context);
        }
    }
    catch (...)
    {
        context.renderer->SetOrigin({0, 0});
        traversing = false;
        throw;
    }
    context.renderer->SetOrigin({0, 0});
    traversing = false;
}
