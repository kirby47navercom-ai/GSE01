#include "stdafx.h"
#include "GameScene.h"
#include "WorldActors.h"
#include "UIActors.h"
#include <algorithm>
#include <cmath>

using namespace SceneStyle;

GameScene::GameScene(SceneContext& sceneContext) : context(sceneContext)
{
    world = &graph.Spawn<Actor>(graph.Root(), "world");
    world->layer = RenderLayer::Ground;
    ui = &graph.Spawn<Actor>(graph.Root(), "ui");
    ui->layer = RenderLayer::HUD;
    auto& hud = graph.Spawn<HUDActor>(*ui, "hud");
    hud.layer = RenderLayer::HUD;
    auto& map = graph.Spawn<MinimapActor>(hud, "minimap");
    map.layer = RenderLayer::HUD;
    map.depthOffset = 1;
    auto& panel = graph.Spawn<PanelActor>(*ui, "panel");
    panel.layer = RenderLayer::Modal;
    auto& debug = graph.Spawn<DebugStatsActor>(*ui, "debug-stats");
    debug.layer = RenderLayer::Modal;
    debug.depthOffset = 100;
    Sync();
}

SceneGraph& GameScene::Graph()
{
    return graph;
}

std::string GameScene::RuntimeName(const char* prefix, uint64_t& id)
{
    if (!id)
    {
        id = context.game.nextActorId++;
    }
    else
    {
        context.game.nextActorId = (std::max)(context.game.nextActorId, id + 1);
    }
    return std::string(prefix) + std::to_string(id);
}

void GameScene::RemoveMissing(Actor& parent)
{
    for (const auto& child : parent.Children())
    {
        if (child->IsDestroyed() || (child->syncGeneration && child->syncGeneration != syncGeneration))
        {
            child->Destroy();
        }
        else
        {
            RemoveMissing(*child);
        }
    }
}

void GameScene::Sync()
{
    auto& game = context.game;
    ++syncGeneration;
    for (const Cell cell : game.active)
    {
        const std::string name = "chunk:" + std::to_string(cell.first) + ":" + std::to_string(cell.second);
        auto& chunk = Keep<Actor>(*world, name);
        chunk.layer = RenderLayer::Ground;
        chunk.position = {cell.first * ChunkSize, cell.second * ChunkSize};
        auto& data = game.chunks.at(cell);
        auto& ground = Keep<GroundActor>(chunk, "ground");
        ground.layer = RenderLayer::Ground;
        ground.hash = data.hash;
        const auto buildings = Buildings(cell, game.seed);
        for (int i = 0; i < 2; ++i)
        {
            auto& building = Keep<BuildingActor>(chunk, "building:" + std::to_string(i));
            building.position = buildings[i].center - chunk.position;
            building.shape = buildings[i];
            building.depthOffset = buildings[i].d * .5f;
            building.sanctuary = cell == Cell{0, 0} && i == 0;

            auto& cache = Keep<CacheActor>(chunk, "cache:" + std::to_string(i));
            cache.position = i ? Vec{180, 550} : Vec{430, 420};
            cache.taken = (data.flags & (i ? 2u : 1u)) != 0;

            const auto& enemy = data.enemies[i];
            if (enemy.hp > 0)
            {
                auto& drone = Keep<DroneActor>(chunk, "drone:" + std::to_string(i));
                drone.position = enemy.pos - chunk.position;
                drone.state = enemy;
                if (enemy.windup > 0)
                {
                    auto& warning = Keep<TelegraphActor>(drone, "attack-warning");
                    warning.layer = RenderLayer::GroundEffects;
                    warning.position = enemy.aim - enemy.pos;
                    warning.progress = std::clamp(1.f - enemy.windup / .65f, 0.f, 1.f);
                }
            }
        }
        for (auto& drop : data.drops)
        {
            auto& actor = Keep<DropActor>(chunk, RuntimeName("drop:", drop.actorId));
            actor.state = drop;
            actor.position = drop.pos - chunk.position;
        }
    }

    auto& player = Keep<PlayerActor>(*world, "player");
    player.position = game.player.pos;
    auto& range = Keep<RingActor>(player, "range");
    range.layer = RenderLayer::GroundEffects;
    range.radius = ShotRange;
    range.width = 1;
    range.color = Alpha(Cyan, .10f);
    if (game.magnetTime > 0)
    {
        auto& magnet = Keep<RingActor>(player, "magnet");
        magnet.layer = RenderLayer::GroundEffects;
        magnet.radius = game.PickupRadius();
        magnet.width = 1;
        magnet.color = Alpha(Violet, .25f);
    }
    if (const Enemy* target = game.AimTarget())
    {
        auto& aim = Keep<RingActor>(*world, "aim");
        aim.layer = RenderLayer::GroundEffects;
        aim.position = target->pos;
        aim.radius = 29;
        aim.color = Alpha(Gold, .85f);
    }
    Keep<TerminalActor>(*world, "terminal").position = {550, 340};
    Keep<CitizenActor>(*world, "citizen").position = {135, 420};
    for (const auto& echo : game.echoes)
    {
        if (Length(echo.pos - game.player.pos) < 1200)
        {
            auto& actor = Keep<EchoActor>(*world, "echo:" + std::to_string(echo.memory.id));
            actor.state = echo;
            actor.position = echo.pos;
        }
    }
    if (game.bossAwake && game.boss.hp > 0)
    {
        auto& boss = Keep<BossActor>(*world, "boss");
        boss.state = game.boss;
        boss.position = game.boss.pos;
        if (game.boss.windup > 0)
        {
            auto& warning = Keep<TelegraphActor>(boss, "attack-warning");
            warning.layer = RenderLayer::GroundEffects;
            warning.position = game.boss.aim - game.boss.pos;
            warning.radius = 125;
            warning.progress = std::clamp(1.f - game.boss.windup / 1.1f, 0.f, 1.f);
        }
    }
    for (auto& projectile : game.projectiles)
    {
        auto& actor = Keep<ProjectileActor>(*world, RuntimeName("projectile:", projectile.actorId));
        actor.position = projectile.pos;
        actor.direction = projectile.direction;
    }
    if (game.dream && !game.secretFound)
    {
        auto& secret = Keep<SecretActor>(*world, "secret");
        secret.layer = RenderLayer::WorldOverlay;
        secret.position = {575, 540};
    }
    auto& weather = Keep<Actor>(*world, "weather");
    weather.layer = RenderLayer::WorldOverlay;
    for (int i = 0; i < 50; ++i)
    {
        auto& rain = Keep<RainActor>(weather, "rain:" + std::to_string(i));
        rain.layer = RenderLayer::WorldOverlay;
        rain.depthOffset = 1;
        rain.position = {
            std::fmod(i * 151.f + game.clock * 18.f, 1280.f), std::fmod(i * 89.f + game.clock * 210.f, 720.f)};
    }
    RemoveMissing(*world);
    graph.CollectDestroyed();
    ui->FindChild("panel")->visible = game.panel != Panel::None;
}

void GameScene::Update(float dt)
{
    const bool paused = context.game.panel != Panel::None;
    context.game.Update(dt);
    Sync();
    if (!paused && context.game.panel == Panel::None)
    {
        graph.Update(dt);
    }
}

void GameScene::Draw()
{
    if (!context.renderer)
    {
        throw std::logic_error("Cannot draw a game scene without a renderer");
    }
    // Input (load, death, panels) can change the model between fixed updates.
    Sync();
    context.renderer->Begin(Ink);
    graph.Draw(context, false);
    context.renderer->EndScene();
    graph.Draw(context, true);
    context.renderer->Flush();
}
