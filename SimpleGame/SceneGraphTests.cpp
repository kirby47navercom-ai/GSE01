#include "stdafx.h"
#include "GameScene.h"
#include "WorldActors.h"
#include "UIActors.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace
{
    class ProbeActor : public Actor
    {
    public:
        ProbeActor(const std::string& name, int& updates, int& destroyed)
            : Actor(name), updates(updates), destroyed(destroyed)
        {
        }

        ~ProbeActor() override
        {
            ++destroyed;
        }

        void Update(float dt) override
        {
            ++updates;
            position.x += dt;
            if (removeOnUpdate)
            {
                Destroy();
            }
        }

        bool removeOnUpdate = false;

    private:
        int& updates;
        int& destroyed;
    };

    bool Contains(const std::vector<const Actor*>& order, const Actor* actor)
    {
        return std::find(order.begin(), order.end(), actor) != order.end();
    }

    class DestroyParentActor : public Actor
    {
    public:
        using Actor::Actor;

        void Update(float) override
        {
            Parent()->Destroy();
        }
    };

    class SpawnDuringUpdateActor : public Actor
    {
    public:
        SpawnDuringUpdateActor(const std::string& name, SceneGraph& graph, bool& rejected)
            : Actor(name), graph(graph), rejected(rejected)
        {
        }

        void Update(float) override
        {
            try
            {
                graph.Spawn<Actor>(*this, "unsafe-child");
            }
            catch (const std::logic_error&)
            {
                rejected = true;
            }
        }

    private:
        SceneGraph& graph;
        bool& rejected;
    };
}

int RunSceneGraphTests()
{
    int checks = 0;
    const auto require = [&](bool condition, const char* name)
    {
        ++checks;
        if (!condition)
        {
            throw std::runtime_error(name);
        }
    };
    try
    {
        int updates = 0, destroyed = 0;
        SceneGraph graph;
        auto& parent = graph.Spawn<Actor>(graph.Root(), "parent");
        parent.position = {100, 200};
        auto& child = graph.Spawn<ProbeActor>(parent, "child", updates, destroyed);
        child.position = {10, 20};
        require(child.Parent() == &parent && Length(child.WorldPosition() - Vec{110, 220}) < .001f,
            "parent translation is inherited");
        parent.position.x += 5;
        require(child.WorldPosition().x == 115, "moving parent moves children");
        auto& other = graph.Spawn<Actor>(graph.Root(), "other");
        other.position = {-50, 30};
        const Vec before = child.WorldPosition();
        require(graph.Reparent(child, other) && child.Parent() == &other
                    && Length(child.WorldPosition() - before) < .001f && !parent.FindChild("child"),
            "reparent keeps world position and transfers ownership");
        require(!graph.Reparent(other, child) && !graph.Reparent(child, child), "cycles rejected");
        SceneGraph foreign;
        require(!graph.Reparent(child, foreign.Root()), "foreign graph parent rejected");
        bool duplicateRejected = false;
        try
        {
            graph.Spawn<Actor>(other, "child");
        }
        catch (const std::logic_error&)
        {
            duplicateRejected = true;
        }
        require(duplicateRejected, "duplicate sibling names rejected");
        other.active = false;
        graph.Update(.25f);
        require(updates == 0, "inactive parent pauses descendant updates");
        other.active = true;
        other.visible = false;
        graph.Update(.25f);
        require(updates == 1 && !Contains(graph.DrawOrder(false), &child),
            "hidden parent hides descendants but does not pause simulation");
        other.visible = true;
        auto& front = graph.Spawn<Actor>(parent, "front");
        front.position = {0, 300};
        const auto order = graph.DrawOrder(false);
        require(std::find(order.begin(), order.end(), &child) < std::find(order.begin(), order.end(), &front),
            "world depth sorts across different parents");
        front.depthOffset = -1000;
        const auto offsetOrder = graph.DrawOrder(false);
        require(std::find(offsetOrder.begin(), offsetOrder.end(), &front)
                    < std::find(offsetOrder.begin(), offsetOrder.end(), &child),
            "depth offset participates in cross-parent sort");
        auto& ui = graph.Spawn<Actor>(graph.Root(), "ui");
        ui.layer = RenderLayer::HUD;
        ui.position = {30, 40};
        auto& widget = graph.Spawn<Actor>(ui, "widget");
        widget.layer = RenderLayer::HUD;
        widget.position = {5, 6};
        require(Length(widget.WorldPosition() - Vec{35, 46}) < .001f, "UI children inherit pixel translation");
        require(!Contains(graph.DrawOrder(false), &ui) && Contains(graph.DrawOrder(true), &ui),
            "HUD stays outside world post processing pass");
        auto& dying = graph.Spawn<ProbeActor>(parent, "dying", updates, destroyed);
        dying.removeOnUpdate = true;
        graph.Spawn<ProbeActor>(dying, "grandchild", updates, destroyed);
        graph.Update(.25f);
        require(!parent.FindChild("dying") && destroyed == 2 && updates == 3,
            "deferred destruction removes descendants without updating them");
        other.Destroy();
        graph.CollectDestroyed();
        require(destroyed == 3 && !graph.Root().FindChild("other"), "subtree cleanup owns each actor once");
        auto& doomed = graph.Spawn<Actor>(graph.Root(), "doomed");
        graph.Spawn<DestroyParentActor>(doomed, "remove-parent");
        graph.Spawn<ProbeActor>(doomed, "sibling", updates, destroyed);
        graph.Update(.25f);
        require(updates == 3 && destroyed == 4 && !graph.Root().FindChild("doomed"),
            "destroying ancestor during update suppresses later siblings");
        bool mutationRejected = false;
        auto& spawner = graph.Spawn<SpawnDuringUpdateActor>(graph.Root(), "spawner", graph, mutationRejected);
        graph.Update(.25f);
        require(mutationRejected && spawner.Children().empty(), "creation during traversal is rejected safely");
        spawner.Destroy();
        graph.CollectDestroyed();

        Game game(42);
        SceneContext context{game};
        require(!context.showDebugStats && !context.showPostSettings, "debug overlays are opt-in");
        GameScene scene(context); // No Renderer or OpenGL context is needed for hierarchy/sync checks.
        Actor* world = scene.Graph().Root().FindChild("world");
        Actor* chunk = world->FindChild("chunk:0:0");
        Actor* player = world->FindChild("player");
        Actor* building = chunk->FindChild("building:0");
        require(dynamic_cast<PlayerActor*>(player) && dynamic_cast<BuildingActor*>(building),
            "live world uses typed actors");
        require(world->FindChild("village-fountain:6") && world->FindChild("resident:73")
                    && chunk->FindChild("building:3"),
            "seven villages, nearby residents and four house plots use scene actors");
        const auto* labels = scene.Graph().Root().FindChild("ui")->FindChild("world-labels");
        require(dynamic_cast<const WorldLabelsActor*>(labels) && labels->layer == RenderLayer::HUD,
            "world nameplates and health bars are composited after post processing");
        require(player->FindChild("range") && world->FindChild("weather")->Children().size() == 50,
            "effects and weather are owned scene nodes");
        scene.Sync();
        require(world->FindChild("player") == player && chunk->FindChild("building:0") == building,
            "unchanged scene actors are retained, not rebuilt every frame");
        auto& custom = scene.Graph().Spawn<Actor>(*world, "custom");
        custom.position = {100, 100};
        scene.Sync();
        require(world->FindChild("custom") == &custom, "model reconciliation preserves custom actors");

        auto& drops = game.chunks.at({0, 0}).drops;
        drops.push_back({{430, 420}, DropKind::Soul, 15, 120});
        drops.push_back({{465, 420}, DropKind::Weapon, 1, 120});
        scene.Sync();
        const std::string firstDrop = "drop:" + std::to_string(drops[0].actorId);
        const std::string secondDrop = "drop:" + std::to_string(drops[1].actorId);
        Actor* retainedDrop = chunk->FindChild(secondDrop);
        drops.erase(drops.begin());
        scene.Sync();
        require(!chunk->FindChild(firstDrop) && chunk->FindChild(secondDrop) == retainedDrop,
            "vector erase removes only the matching drop actor");
        require(Length(retainedDrop->WorldPosition() - drops[0].pos) < .001f,
            "drop transform survives vector reallocation");
        game.projectiles.push_back({{400, 420}, {1, 0}, ShotRange, 24});
        scene.Sync();
        const std::string projectile = "projectile:" + std::to_string(game.projectiles.front().actorId);
        require(dynamic_cast<ProjectileActor*>(world->FindChild(projectile)), "projectile has a scene actor");
        game.projectiles.clear();
        game.bossAwake = true;
        game.boss.hp = BossMaxHp;
        game.boss.windup = .5f;
        game.boss.aim = {1000, 450};
        scene.Sync();
        require(!world->FindChild(projectile) && world->FindChild("boss")->FindChild("attack-warning"),
            "projectile cleanup and boss child warning are synchronized");
        Actor* boss = world->FindChild("boss");
        require(Length(boss->FindChild("attack-warning")->WorldPosition() - game.boss.aim) < .001f,
            "attack warning uses fixed aim in parent-relative coordinates");
        game.bossAwake = false;
        scene.Sync();
        require(!world->FindChild("boss"), "boss disappearance removes warning subtree");
        game.Die();
        scene.Sync();
        require(dynamic_cast<EchoActor*>(world->FindChild("echo:1"))
                    && scene.Graph().Root().FindChild("ui")->FindChild("panel")->visible,
            "death creates inherited actor and modal panel");
        const Vec pausedPosition = game.player.pos;
        game.keys['d'] = true;
        scene.Update(1.f / 60);
        require(Length(game.player.pos - pausedPosition) == 0, "scene update preserves pause rules");
        game.player.pos = {3000, 3000};
        game.Nearby();
        scene.Sync();
        require(!world->FindChild("chunk:0:0") && world->FindChild("chunk:4:4"),
            "inactive chunk actors unload while model data remains");
        game.player.pos = {320, 380};
        game.Nearby();
        scene.Sync();
        require(world->FindChild("chunk:0:0")->FindChild(secondDrop), "revisiting reconstructs persisted drops");
        game = Game(99); // Models may be replaced by Load; actors must never retain vector/map element pointers.
        scene.Sync();
        require(!world->FindChild("echo:1") && !world->FindChild("chunk:0:0")->FindChild(secondDrop)
                    && world->FindChild("player") == player,
            "model replacement removes obsolete state without dangling entity pointers");

        game.StartLetterChapter();
        scene.Sync();
        const auto hasBackdrop = [&](const char* name)
        {
            const auto* tile = world->FindChild(name);
            return tile && dynamic_cast<const GroundActor*>(tile->FindChild("ground"))
                && dynamic_cast<const BuildingActor*>(tile->FindChild("building:0"))
                && !tile->FindChild("cache:0") && !tile->FindChild("drone:0");
        };
        require(hasBackdrop("chunk:-2:0") && hasBackdrop("chunk:2:0") && hasBackdrop("chunk:0:2"),
            "letter chapter renders ground and buildings beyond the playable lane");
        require(game.active.size() == 3 && game.chunks.size() == 3
                    && world->FindChild("chunk:0:0")->FindChild("cache:0")
                    && !game.ChapterAllows({650, 420}),
            "backdrop leaves encounter, save and movement boundaries unchanged");

        game.chapter.route = LetterChapter::Route::Night;
        game.player.pos = {350, -3200};
        game.Nearby();
        scene.Sync();
        require(hasBackdrop("chunk:-2:-5") && !world->FindChild("chunk:-2:0")
                    && !game.chunks.count({-2, -5}),
            "letter backdrop follows the player and discards old render-only actors");
        std::cout << checks << " scene graph checks passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "SCENE GRAPH FAILED: " << error.what() << "\n";
        return 1;
    }
}
