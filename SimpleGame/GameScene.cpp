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
    auto& labels = graph.Spawn<WorldLabelsActor>(*ui, "world-labels");
    labels.layer = RenderLayer::HUD;
    labels.depthOffset = -1;
    auto& hud = graph.Spawn<HUDActor>(*ui, "hud");
    hud.layer = RenderLayer::HUD;
    auto& map = graph.Spawn<MinimapActor>(hud, "minimap");
    map.layer = RenderLayer::HUD;
    map.depthOffset = 1;
    map.position = {0, -96};
    auto& panel = graph.Spawn<PanelActor>(*ui, "panel");
    panel.layer = RenderLayer::Modal;
    auto& debug = graph.Spawn<DebugStatsActor>(*ui, "debug-stats");
    debug.layer = RenderLayer::Modal;
    debug.depthOffset = 100;
    auto& society = graph.Spawn<SocietyHUDActor>(*ui, "society-hud");
    society.layer = RenderLayer::HUD;
    society.depthOffset = 10;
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
    needsSync = false;
    auto& game = context.game;
    ++syncGeneration;
    const auto syncChunk = [&](Cell cell, Chunk& data)
    {
        const std::string name = "chunk:" + std::to_string(cell.first) + ":" + std::to_string(cell.second);
        auto& chunk = Keep<Actor>(*world, name);
        chunk.layer = RenderLayer::Ground;
        chunk.position = {cell.first * ChunkSize, cell.second * ChunkSize};
        auto& ground = Keep<GroundActor>(chunk, "ground");
        ground.layer = RenderLayer::Ground;
        ground.hash = data.hash;
        const int village = VillageAt(chunk.position + Vec{320,420});
        if (village >= 0 && Villages()[village].cell == cell)
        {
            auto& vault = Keep<CacheActor>(chunk, "village-vault");
            vault.position = VillageCenter(village) - chunk.position + Vec{30,0};
            vault.taken = game.councils[village].vault == 0;
        }
        const auto buildings = Buildings(cell, game.seed);
        for (int i = 0; i < static_cast<int>(buildings.size()); ++i)
        {
            if (buildings[i].w > 0)
            {
                auto& building = Keep<BuildingActor>(chunk, "building:" + std::to_string(i));
                building.position = buildings[i].center - chunk.position;
                building.shape = buildings[i];
                building.depthOffset = buildings[i].d * .5f;
                building.sanctuary = game.InTown(buildings[i].center) && i == 0;
                building.homeSlot = HouseSlot(cell, i);
            }

            if (i >= 2)
            {
                continue;
            }

            auto& cache = Keep<CacheActor>(chunk, "cache:" + std::to_string(i));
            cache.position = i ? Vec{180, 550} : Vec{430, 420};
            cache.taken = (data.flags & (i ? 2u : 1u)) != 0;

            const auto& enemy = data.enemies[i];
            if (enemy.hp > 0)
            {
                auto& drone = Keep<DroneActor>(chunk, "drone:" + std::to_string(i));
                drone.position = enemy.pos - chunk.position;
                drone.state = enemy;
                drone.motion.ObserveAction(enemy.cooldown, enemy.aim - enemy.pos);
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
    };

    for (const Cell cell : game.active)
    {
        syncChunk(cell, game.chunks.at(cell));
    }

    auto& player = Keep<PlayerActor>(*world, "player");
    for (const auto& npc : game.residents)
    {
        if (npc.body.hp > 0 && Length(npc.body.pos - game.player.pos) < 1400)
        {
            auto& actor = Keep<ResidentActor>(*world, "resident:" + std::to_string(npc.id));
            actor.position = npc.body.pos;
            // Rendering does not need to copy seven news records and their strings every frame.
            actor.state.id = npc.id;
            actor.state.job = npc.job;
            actor.state.body = npc.body;
            actor.motion.ObserveAction(
                npc.timer, actor.motion.facing, npc.intent == Intent::Hunt || npc.intent == Intent::Raid);
        }
    }
    const Vec landmarks[] = {{350, 570}, {840, 420}, {-240, 420}, {350, 1060}};
    for (const auto& village : Villages())
    {
        if (village.id == 0)
        {
            continue;
        }
        auto& fountain = Keep<DreamLandmarkActor>(*world, "village-fountain:" + std::to_string(village.id));
        fountain.position = {village.cell.first * ChunkSize + 350, village.cell.second * ChunkSize + 570};
        fountain.kind = 0;
    }
    for (int i = 0; i < 4; ++i)
    {
        auto& landmark = Keep<DreamLandmarkActor>(*world, "dream-landmark:" + std::to_string(i));
        landmark.position = landmarks[i];
        landmark.kind = i;
    }
    player.position = game.player.pos;
    player.motion.ObserveAction(game.attackCooldown, game.shotDirection);
    auto& range = Keep<RingActor>(player, "range");
    range.layer = RenderLayer::GroundEffects;
    range.radius = ShotRange;
    range.width = 1;
    range.color = Alpha(Cyan, .10f);
    range.visible = context.showDebugStats;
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
    Keep<TerminalActor>(*world, "terminal").position = LetterChapter::Shop;
    Keep<CitizenActor>(*world, "citizen").position = LetterChapter::Sender;
    if (game.chapter.enabled && Length(game.player.pos - LetterChapter::Night) < 1100)
    {
        auto& receiver = Keep<TerminalActor>(*world, "night-receiver");
        receiver.position = LetterChapter::Night + Vec{24, 0};
        receiver.receiver = true;
    }
    if (game.chapter.enabled && game.chapter.stage != LetterChapter::Stage::Complete)
    {
        const auto mark = [&](const char* name, Vec pos, Color color)
        {
            if (Length(pos - game.player.pos) > 850)
            {
                return;
            }
            auto& ring = Keep<RingActor>(*world, name);
            ring.layer = RenderLayer::GroundEffects;
            ring.position = pos;
            ring.radius = 35;
            ring.width = 3;
            ring.color = color;
        };
        const auto goals = game.ChapterDestinations();
        mark(goals.alternate ? "letter-shop" : "letter-target", goals.primary, Gold);
        if (goals.alternate) mark("letter-signal", *goals.alternate, Violet);
        if (game.chapter.stage == LetterChapter::Stage::Road)
        {
            if (!game.chapter.hiddenMail && game.chapter.heardSignals < 3)
            {
                mark("letter-relay", LetterChapter::Relays[game.chapter.heardSignals], Violet);
                const Vec next = LetterChapter::Relays[game.chapter.heardSignals];
                if (Length(next - game.player.pos) <= 850)
                    Keep<TerminalActor>(*world, "letter-relay-terminal").position = next + Vec{42, 0};
            }
            if (game.chapter.postboxClue && game.chapter.heardSignals == 3 && !game.chapter.hiddenMail)
            {
                mark("letter-postbox", LetterChapter::Postbox, Violet);
                if (Length(LetterChapter::Postbox - game.player.pos) <= 850)
                {
                    auto& postbox = Keep<SecretActor>(*world, "letter-postbox-model");
                    postbox.position = LetterChapter::Postbox + Vec{35, 0};
                    postbox.mailbox = true;
                }
            }
        }
    }
    const size_t firstEcho = game.chapter.enabled && !game.echoes.empty() ? game.echoes.size() - 1 : 0;
    for (size_t i = firstEcho; i < game.echoes.size(); ++i)
    {
        const auto& echo = game.echoes[i];
        if (Length(echo.pos - game.player.pos) < 1200)
        {
            auto& actor = Keep<EchoActor>(*world, "echo:" + std::to_string(echo.memory.id));
            actor.state = echo;
            actor.motion.ObserveAction(echo.cooldown, actor.motion.facing);
            actor.position = echo.pos;
        }
    }
    if (game.bossAwake && game.boss.hp > 0)
    {
        auto& boss = Keep<BossActor>(*world, "boss");
        boss.state = game.boss;
        boss.motion.ObserveAction(game.boss.cooldown, game.boss.aim - game.boss.pos);
        boss.position = game.boss.pos;
        if (game.boss.windup > 0)
        {
            auto& warning = Keep<TelegraphActor>(boss, "attack-warning");
            warning.layer = RenderLayer::GroundEffects;
            warning.position = game.boss.aim - game.boss.pos;
            warning.radius = BossWaveRadius;
            warning.seal = 0;
            if (game.chapter.stage == LetterChapter::Stage::Twins)
            {
                warning.radius = LetterChapter::TwinRadius;
                warning.seal = game.chapter.stampStep == 2 ? 2 : 1;
            }
            if (game.chapter.stage == LetterChapter::Stage::Twins && game.chapter.stampStep == 0)
            {
                warning.position.x -= LetterChapter::TwinOffset;
                auto& twin = Keep<TelegraphActor>(boss, "twin-warning");
                twin.layer = warning.layer;
                twin.position = warning.position + Vec{2 * LetterChapter::TwinOffset, 0};
                twin.radius = warning.radius;
                twin.seal = 2;
                twin.progress = std::clamp(1.f - game.boss.windup / 1.1f, 0.f, 1.f);
            }
            warning.progress = std::clamp(1.f - game.boss.windup / (game.chapter.stampStep == 2 ? .58f : 1.1f), 0.f, 1.f);
        }
    }
    if (game.chapter.stage == LetterChapter::Stage::Twins && game.chapter.impactTime > 0)
    {
        for (int seal : {1,2})
        {
            if (game.chapter.impactSeal && game.chapter.impactSeal != seal) continue;
            auto& stamp = Keep<TelegraphActor>(*world, seal == 1 ? "stamp-left" : "stamp-right");
            stamp.layer = RenderLayer::GroundEffects;
            stamp.position = game.chapter.impactAim;
            if (!game.chapter.impactSeal) stamp.position.x += (seal == 1 ? -1 : 1) * LetterChapter::TwinOffset;
            stamp.radius = LetterChapter::TwinRadius;
            stamp.seal = seal;
            stamp.impact = true;
        }
    }
    for (auto& projectile : game.projectiles)
    {
        auto& actor = Keep<ProjectileActor>(*world, RuntimeName("projectile:", projectile.actorId));
        actor.position = projectile.pos;
        actor.direction = projectile.direction;
        actor.lastTravel = projectile.lastTravel;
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
        rain.position = game.camera
                        + Vec{std::fmod(i * 151.f + game.clock * 7.f, 1280.f) - 640,
                            std::fmod(i * 89.f + game.clock * 12.f, 720.f) - 360};
    }
    RemoveMissing(*world);
    graph.CollectDestroyed();
    ui->FindChild("panel")->visible = game.panel != Panel::None;
}

void GameScene::Update(float dt)
{
    const bool paused = context.game.panel != Panel::None || context.game.showSociety;
    previousPlayer = context.game.player.pos;
    previousCamera = context.game.camera;
    const int life = context.game.player.id;
    const int previousHp = context.game.player.hp;
    const int previousHits = context.game.player.hits;
    const int previousKills = context.game.player.kills;
    context.game.Update(dt);
    hasMotion = !paused && context.game.panel == Panel::None && life == context.game.player.id;
    const Life& player = context.game.player;
    if (hasMotion)
    {
        const int lost = previousHp - player.hp;
        if (lost > 0 && lost <= 60)
        {
            hurt = 1.f;
            shake = (std::max)(shake, (std::min)(12.f, 4.f + lost * .35f));
        }
        if (player.kills > previousKills && player.kills - previousKills <= 4) shake = (std::max)(shake, 3.5f);
        else if (player.hits > previousHits && player.hits - previousHits <= 4) shake = (std::max)(shake, 1.2f);
    }
    if (!paused)
    {
        hurt = (std::max)(0.f, hurt - dt * 2.2f);
        shake *= std::exp(-dt * 11.f);
    }
    if (!paused || needsSync)
        Sync();
    if (!paused && context.game.panel == Panel::None && !context.game.showSociety)
    {
        graph.Update(dt);
    }
}

void GameScene::Draw(float alpha)
{
    if (!context.renderer)
    {
        throw std::logic_error("Cannot draw a game scene without a renderer");
    }
    // Input (load, death, panels) can change the model between fixed updates.
    if (needsSync)
        Sync();
    alpha = hasMotion ? std::clamp(alpha, 0.f, 1.f) : 1.f;
    context.interpolation = alpha;
    context.renderPlayer = context.game.player.pos + (previousPlayer - context.game.player.pos) * (1.f - alpha);
    context.renderCamera = context.game.camera + (previousCamera - context.game.camera) * (1.f - alpha);
    const auto panel = context.game.panel;
    const bool live = panel == Panel::None && !context.game.showSociety;
    if (live && context.screenShake && shake > .05f)
    {
        // Two incommensurate sines give a jitter that is deterministic for captures.
        const float t = context.game.clock;
        context.renderCamera = context.renderCamera
                               + Vec{std::sin(t * 71.f), std::sin(t * 53.f + 1.7f)} * shake;
    }
    const Life& player = context.game.player;
    const float health = player.maxHp > 0 ? float(player.hp) / player.maxHp : 1.f;
    // Below 30% HP the rim breathes at a resting heart rate until the player heals.
    const float danger = live && player.hp > 0 && health < .3f
                             ? (std::min)(1.f, (.3f - health) / .2f) * (.25f + .15f * std::sin(context.game.clock * 7.5f)) : 0.f;
    context.renderer->post.hurt = live ? (std::max)(hurt * .85f, danger) : 0.f;
    const bool worldVisible = (panel == Panel::None && !context.game.showSociety)
                              || panel == Panel::Citizen || panel == Panel::Echo;
    // The distant empty pixels match the fully fogged ground in WorldLit.fs, with no extra shadow or geometry.
    const Color horizon = context.game.dream ? Color{.329f,.258f,.338f,1} : Color{.184f,.248f,.246f,1};
    context.renderer->Begin(worldVisible ? horizon : Ink, worldVisible);
    if (worldVisible)
    {
        context.renderer->BeginWorld3D(
            context.renderCamera.x, context.renderCamera.y, context.game.clock, context.game.dream);
        graph.Draw(context, false);
        context.renderer->EndWorld3D();
    }
    context.renderer->EndScene();
    graph.Draw(context, true);
    context.renderer->Flush();
}
