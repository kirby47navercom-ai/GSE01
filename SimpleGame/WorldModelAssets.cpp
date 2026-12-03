#include "stdafx.h"
#include "WorldRenderer.h"
#include <algorithm>
#include <cstddef>
#include <iostream>
#include <stdexcept>

using namespace World3D;

void WorldRenderer::BindDetail(GLuint texture)
{
    glUniform1i(detailEnabled, texture != 0);
    if (texture)
    {
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, texture);
    }
}

void WorldRenderer::ReleaseModelAsset(LoadedAsset& asset)
{
    for (const auto& part : asset.parts)
    {
        glDeleteVertexArrays(1, &part.mesh.vao);
        glDeleteBuffers(1, &part.mesh.vbo);
        glDeleteBuffers(1, &part.mesh.indexBuffer);
    }
    if (asset.ownsPoseTexture)
    {
        glDeleteTextures(1, &asset.poseTexture);
    }
    asset = {};
}

bool WorldRenderer::LoadModelAsset(const Assets::AssetFile& source, Renderer& owner, ImageCache& images,
    const LoadedAsset* sharedRig)
{
    if (modelAssets.count(source.id))
    {
        return true;
    }
    LoadedAsset loaded;
    try
    {
        Assets::Model model;
        std::string error;
        if (!Assets::LoadGlb(source.file, model, error))
        {
            throw std::runtime_error(error);
        }
        for (const auto& setting : source.loops)
        {
            const auto clip = std::find_if(model.clips.begin(),
                model.clips.end(),
                [&](const Assets::Clip& c)
                {
                    return c.name == setting.first;
                });
            if (clip == model.clips.end())
            {
                throw std::runtime_error("Manifest clip missing from GLB: " + setting.first);
            }
            clip->loop = setting.second;
        }
        std::vector<M4> bindWorld;
        if (!Assets::SampleNodes(model, -1, 0, bindWorld))
        {
            throw std::runtime_error("Invalid shared-rig bind pose");
        }
        for (const auto& joint : model.joints)
        {
            loaded.bindings.push_back({model.nodes[joint.node].name, joint.inverseBind, bindWorld[joint.node]});
        }
        if (sharedRig)
        {
            std::vector<int> remap;
            for (const auto& binding : loaded.bindings)
            {
                const auto target = std::find_if(sharedRig->bindings.begin(),
                    sharedRig->bindings.end(),
                    [&](const LoadedAsset::Binding& candidate)
                    {
                        return candidate.name == binding.name;
                    });
                if (target == sharedRig->bindings.end())
                {
                    throw std::runtime_error("Part bone missing from common skeleton: " + binding.name);
                }
                for (size_t i = 0; i < 16; ++i)
                {
                    if (std::abs(target->inverseBind.v[i] - binding.inverseBind.v[i]) > .001f
                        || std::abs(target->worldBind.v[i] - binding.worldBind.v[i]) > .001f)
                    {
                        throw std::runtime_error("Part bind pose differs from common skeleton: " + binding.name);
                    }
                }
                remap.push_back(static_cast<int>(target - sharedRig->bindings.begin()));
            }
            for (auto& part : model.parts)
            {
                for (auto& vertex : part.vertices)
                {
                    for (auto& joint : vertex.joints)
                    {
                        joint = static_cast<float>(remap.at(static_cast<size_t>(joint)));
                    }
                }
            }
            loaded.poses = sharedRig->poses;
            loaded.poseTexture = sharedRig->poseTexture;
            loaded.ownsPoseTexture = false;
            loaded.speeds = sharedRig->speeds;
        }
        else
        {
            if (!Assets::BakePoses(model, source.fps, loaded.poses, error))
            {
                throw std::runtime_error(error);
            }
            GLint limit = 0;
            glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
            if (loaded.poses.bones * 4 > limit || loaded.poses.frames > limit)
            {
                throw std::runtime_error("Pose atlas exceeds GPU texture limit");
            }
            glGenTextures(1, &loaded.poseTexture);
            glBindTexture(GL_TEXTURE_2D, loaded.poseTexture);
            glTexImage2D(GL_TEXTURE_2D,
                0,
                GL_RGBA32F,
                loaded.poses.bones * 4,
                loaded.poses.frames,
                0,
                GL_RGBA,
                GL_FLOAT,
                loaded.poses.matrices.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            GLint width = 0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
            if (!loaded.poseTexture || width != loaded.poses.bones * 4)
            {
                throw std::runtime_error("Pose atlas GPU upload failed");
            }
        }
        std::vector<GLuint> textures;
        for (size_t i = 0; i < model.images.size(); ++i)
        {
            const auto cached = images.find(model.images[i]);
            if (cached != images.end())
            {
                textures.push_back(cached->second);
                continue;
            }
            const auto key = std::filesystem::path(source.file.wstring() + L".image-" + std::to_wstring(i));
            const GLuint texture = owner.LoadSprite(key, false, &model.images[i]).texture;
            if (!texture)
            {
                throw std::runtime_error("Embedded PNG/JPEG upload failed");
            }
            textures.push_back(texture);
            images.emplace(std::move(model.images[i]), texture);
        }
        loaded.low = model.low;
        loaded.high = model.high;
        if (!sharedRig)
        {
            loaded.speeds = source.speeds;
        }
        loaded.parts.reserve(model.parts.size());
        for (const auto& part : model.parts)
        {
            loaded.parts.emplace_back();
            auto& target = loaded.parts.back();
            target.name = part.name;
            target.material = model.materials[part.material];
            auto& mesh = target.mesh;
            mesh.texture = target.material.image < 0 ? 0 : textures.at(target.material.image);
            static const std::map<std::string, std::string> finishes{
                {"mat-asphalt","asphalt_04"}, {"mat-paving","concrete_pavement"}, {"mat-stone","brushed_concrete"},
                {"mat-darkstone","brushed_concrete"}, {"mat-steel","metal_plate"}, {"mat-gold","metal_plate"},
                {"mat-cloth","denim_fabric"}, {"mat-lining","denim_fabric"}, {"mat-wood","oak_wood_planks"},
                {"mat-leather","brown_leather"}};
            const auto& name = target.material.name;
            if (name == "mat-wood" && source.id.find("env-tree") == 0)
                mesh.detail = detailMaps.at("bark_brown_01");
            else if (name.rfind("mob-mat-", 0) == 0 && name != "mob-mat-eye" && name != "mob-mat-nose"
                     && name != "mob-mat-hoof" && name != "mob-mat-antler")
                mesh.detail = detailMaps.at("faux_fur_geometric");
            else if (const auto found = finishes.find(name); found != finishes.end())
                mesh.detail = detailMaps.at(found->second);
            mesh.count = static_cast<GLsizei>(part.vertices.size());
            glGenVertexArrays(1, &mesh.vao);
            glGenBuffers(1, &mesh.vbo);
            glBindVertexArray(mesh.vao);
            glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
            glBufferData(
                GL_ARRAY_BUFFER, part.vertices.size() * sizeof(Assets::Vertex), part.vertices.data(), GL_STATIC_DRAW);
            GLint bytes = 0;
            glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
            if (!mesh.vao || !mesh.vbo || bytes != part.vertices.size() * sizeof(Assets::Vertex))
            {
                throw std::runtime_error("GLB vertex GPU upload failed");
            }
            if (!part.indices.empty())
            {
                glGenBuffers(1, &mesh.indexBuffer);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.indexBuffer);
                const auto size = part.indices.size() * sizeof(unsigned int);
                glBufferData(GL_ELEMENT_ARRAY_BUFFER, size, part.indices.data(), GL_STATIC_DRAW);
                glGetBufferParameteriv(GL_ELEMENT_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
                if (!mesh.indexBuffer || bytes != size)
                    throw std::runtime_error("GLB index GPU upload failed");
                mesh.count = static_cast<GLsizei>(part.indices.size());
            }
            for (const GLuint attribute : {0u, 1u, 8u, 9u, 10u})
            {
                glEnableVertexAttribArray(attribute);
            }
            glVertexAttribPointer(0,
                3,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Assets::Vertex),
                reinterpret_cast<void*>(offsetof(Assets::Vertex, position)));
            glVertexAttribPointer(1,
                3,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Assets::Vertex),
                reinterpret_cast<void*>(offsetof(Assets::Vertex, normal)));
            glVertexAttribPointer(
                8, 2, GL_FLOAT, GL_FALSE, sizeof(Assets::Vertex), reinterpret_cast<void*>(offsetof(Assets::Vertex, u)));
            glVertexAttribPointer(9,
                4,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Assets::Vertex),
                reinterpret_cast<void*>(offsetof(Assets::Vertex, joints)));
            glVertexAttribPointer(10,
                4,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Assets::Vertex),
                reinterpret_cast<void*>(offsetof(Assets::Vertex, weights)));
            glBindBuffer(GL_ARRAY_BUFFER, instances);
            for (GLuint column = 0; column < 4; ++column)
            {
                glEnableVertexAttribArray(2 + column);
                glVertexAttribPointer(2 + column,
                    4,
                    GL_FLOAT,
                    GL_FALSE,
                    sizeof(Item),
                    reinterpret_cast<void*>(column * 4 * sizeof(float)));
                glVertexAttribDivisor(2 + column, 1);
            }
            glEnableVertexAttribArray(6);
            glVertexAttribPointer(
                6, 4, GL_FLOAT, GL_FALSE, sizeof(Item), reinterpret_cast<void*>(offsetof(Item, color)));
            glVertexAttribDivisor(6, 1);
            glEnableVertexAttribArray(7);
            glVertexAttribPointer(7,
                1,
                GL_FLOAT,
                GL_FALSE,
                sizeof(Item),
                reinterpret_cast<void*>(offsetof(Item, color) + offsetof(Color, emission)));
            glVertexAttribDivisor(7, 1);
            glEnableVertexAttribArray(11);
            glVertexAttribPointer(
                11, 4, GL_FLOAT, GL_FALSE, sizeof(Item), reinterpret_cast<void*>(offsetof(Item, animation)));
            glVertexAttribDivisor(11, 1);
            for (auto& batch : target.items)
            {
                batch.reserve(64);
            }
        }
        // Only clip metadata is needed after GPU upload; no per-frame disk IO or CPU pose baking.
        if (!sharedRig && loaded.poses.frames == 1)
        {
            const auto identity = M4::Identity();
            loaded.usesPose = !std::all_of(loaded.poses.matrices.begin(), loaded.poses.matrices.end(),
                [&](const M4& matrix) { return matrix.v == identity.v; });
        }
        std::vector<M4>().swap(loaded.poses.matrices);
        const size_t count = loaded.parts.size();
        modelAssets.emplace(source.id, std::move(loaded));
        std::cout << "[Assets] Loaded " << source.id << " parts=" << count << "\n";
        return true;
    }
    catch (const std::exception& error)
    {
        std::wcerr << L"[Assets] " << source.file.wstring() << L" : " << error.what() << L"\n";
        ReleaseModelAsset(loaded);
        return false;
    }
}

void WorldRenderer::LoadModelAssets(const std::filesystem::path& directory, Renderer& owner)
{
    std::string error;
    if (!Assets::LoadModelCatalog(directory, assetCatalog, error))
    {
        std::cerr << "[Assets] Catalog unavailable; legacy models remain active: " << error << '\n';
        return;
    }
    ImageCache images;
    for (const auto& entry : assetCatalog.files)
    {
        LoadModelAsset(entry.second, owner, images);
    }
    for (const auto& entry : assetCatalog.partFallbacks)
    {
        const auto bundle = modelAssets.find("npc");
        const bool present = bundle != modelAssets.end()
                             && std::any_of(bundle->second.parts.begin(),
                                 bundle->second.parts.end(),
                                 [&](const AssetPart& part)
                                 {
                                     return part.name == entry.first;
                                 });
        if (!present && LoadModelAsset(entry.second, owner, images, bundle == modelAssets.end() ? nullptr : &bundle->second))
        {
            assetCatalog.partAssets[entry.first] = entry.first;
        }
    }
    modularCharactersReady = CanAssemble(assetCatalog.player) && CanAssemble(assetCatalog.orphe)
                             && CanAssemble(assetCatalog.echo) && modelAssets.count("env-building-01-village-house");
    for (const auto& entry : assetCatalog.residents)
    {
        if (!CanAssemble(entry.second))
        {
            modularCharactersReady = false;
            std::cerr << "[Assets] Incomplete appearance for NPC " << entry.first << "; using legacy fallback\n";
        }
    }
}

void WorldRenderer::QueueAssetPart(AssetPart& part,
    const M4& model,
    const std::array<float, 4>& frames,
    Color tint,
    const Assets::Appearance* appearance)
{
    auto color = part.material.color;
    if (appearance)
    {
        const auto colorOverride = appearance->colors.find(part.material.name);
        if (colorOverride != appearance->colors.end())
        {
            color = colorOverride->second;
        }
    }
    const Color encoded{std::pow((std::max)(0.f, color[0]), 1.f / 2.2f) * tint.r,
        std::pow((std::max)(0.f, color[1]), 1.f / 2.2f) * tint.g,
        std::pow((std::max)(0.f, color[2]), 1.f / 2.2f) * tint.b,
        color[3] * tint.a,
        (std::max)({part.material.emission.x, part.material.emission.y, part.material.emission.z, tint.emission})};
    part.items[part.material.blend || encoded.a < .95f ? 1 : 0].push_back({model, encoded, frames});
}

bool WorldRenderer::ModelAsset(const std::string& id,
    V3 position,
    V3 scale,
    float yaw,
    const std::string& clip,
    float seconds,
    Color tint,
    float travelled)
{
    if (id == "npc")
    {
        return false; // This bundle contains mutually exclusive modular alternatives.
    }
    const auto found = modelAssets.find(id);
    if (found == modelAssets.end())
    {
        return false;
    }
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
    {
        return false;
    }
    if (std::abs(position.x - cameraX) > 2200 || std::abs(position.z - cameraZ) > 2200)
    {
        return true;
    }
    if (!std::isfinite(scale.x) || !std::isfinite(scale.y) || !std::isfinite(scale.z) || scale.x <= 0 || scale.y <= 0
        || scale.z <= 0 || !std::isfinite(yaw) || !std::isfinite(seconds))
    {
        return false;
    }
    position.x -= cameraX;
    position.z -= cameraZ;
    const M4 transform = Model(position, scale, yaw);
    auto& asset = found->second;
    if (!asset.usesPose)
    {
        const auto& m = transform.v;
        const V3 local = (asset.high + asset.low) * .5f;
        const V3 size = (asset.high - asset.low) * .5f;
        const V3 center{m[0]*local.x + m[8]*local.z + m[12], m[5]*local.y + m[13],
            m[2]*local.x + m[10]*local.z + m[14]};
        const float halfHeight = size.y * scale.y;
        const float shadowMargin = .65f * (std::abs(center.y) + halfHeight) + 8;
        if (OutsideView(view, center, {std::abs(m[0])*size.x + std::abs(m[8])*size.z + shadowMargin,
            halfHeight + shadowMargin, std::abs(m[2])*size.x + std::abs(m[10])*size.z + shadowMargin}))
            return true;
    }
    const auto speed = asset.speeds.find(clip);
    if (travelled >= 0 && std::isfinite(travelled) && speed != asset.speeds.end() && speed->second > 0)
    {
        seconds = travelled / (scale.z * speed->second);
    }
    if (!asset.poses.clips.empty() && !clip.empty()
        && std::none_of(asset.poses.clips.begin(),
            asset.poses.clips.end(),
            [&](const Assets::BakedClip& c)
            {
                return c.name == clip;
            }))
    {
        return false;
    }
    const auto frames = Assets::Frames(asset.poses, clip, seconds);
    for (auto& part : asset.parts)
    {
        QueueAssetPart(part, transform, frames, tint);
    }
    return true;
}

bool WorldRenderer::CanAssemble(const Assets::Appearance& appearance) const
{
    if (appearance.parts[0].empty())
    {
        return false;
    }
    for (const auto& name : appearance.parts)
    {
        if (name.empty())
        {
            continue;
        }
        const auto source = assetCatalog.partAssets.find(name);
        if (source == assetCatalog.partAssets.end())
        {
            return false;
        }
        const auto asset = modelAssets.find(source->second);
        if (asset == modelAssets.end()
            || std::none_of(asset->second.parts.begin(),
                asset->second.parts.end(),
                [&](const AssetPart& part)
                {
                    return part.name == name;
                }))
        {
            return false;
        }
    }
    return true;
}

bool WorldRenderer::QueueAppearance(const Assets::Appearance& appearance,
    float x,
    float z,
    float height,
    float facingX,
    float facingZ,
    float phase,
    Color tint,
    CharacterClip clip)
{
    // Validate before queuing so missing parts cannot leave a half-rendered body.
    if (!CanAssemble(appearance) || height <= 0 || !std::isfinite(height) || !std::isfinite(phase))
    {
        return false;
    }
    const float scale = height / assetCatalog.characterHeight;
    // The new GLBs face +Z, unlike the previous VRM exports which face -Z.
    const M4 transform = Model({x - cameraX, 0, z - cameraZ}, {scale, scale, scale}, std::atan2(facingX, facingZ));
    const auto& asset = modelAssets.at(assetCatalog.partAssets.at(appearance.parts[0]));
    std::string wanted = clip == CharacterClip::Walk ? "walk" : clip == CharacterClip::Attack ? "attack" : "idle";
    auto track = std::find_if(asset.poses.clips.begin(),
        asset.poses.clips.end(),
        [&](const Assets::BakedClip& c)
        {
            return c.name == wanted;
        });
    if (track == asset.poses.clips.end())
    {
        wanted = "idle";
        track = std::find_if(asset.poses.clips.begin(),
            asset.poses.clips.end(),
            [](const Assets::BakedClip& c)
            {
                return c.name == "idle";
            });
    }
    float seconds = worldClock;
    if (wanted == "walk")
    {
        const auto speed = asset.speeds.find(wanted);
        seconds = speed != asset.speeds.end() && speed->second > 0
                      ? phase * 80 / (scale * speed->second)
                      : phase * (track == asset.poses.clips.end() ? 1.f : track->duration);
    }
    else if (wanted == "attack" && track != asset.poses.clips.end())
    {
        seconds = phase * track->duration;
    }
    return QueueAppearanceClip(appearance, transform, wanted, seconds, tint);
}

bool WorldRenderer::QueueAppearanceClip(
    const Assets::Appearance& appearance, const M4& transform, const std::string& clip, float seconds, Color tint)
{
    if (!CanAssemble(appearance) || !std::isfinite(seconds))
    {
        return false;
    }
    for (const auto& name : appearance.parts)
    {
        if (name.empty())
        {
            continue;
        }
        const auto& asset = modelAssets.at(assetCatalog.partAssets.at(name));
        if (!clip.empty() && !asset.poses.clips.empty()
            && std::none_of(asset.poses.clips.begin(),
                asset.poses.clips.end(),
                [&](const Assets::BakedClip& c)
                {
                    return c.name == clip;
                }))
        {
            return false;
        }
    }
    for (const auto& name : appearance.parts)
    {
        if (name.empty())
        {
            continue;
        }
        auto& asset = modelAssets.at(assetCatalog.partAssets.at(name));
        const auto frames = Assets::Frames(asset.poses, clip, seconds);
        for (auto& part : asset.parts)
        {
            if (part.name == name)
            {
                QueueAssetPart(part, transform, frames, tint, &appearance);
            }
        }
    }
    return true;
}

bool WorldRenderer::CharacterAsset(
    int appearanceId, V3 position, float height, float yaw, const std::string& clip, float seconds, Color tint)
{
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) || !std::isfinite(height)
        || height <= 0 || !std::isfinite(yaw) || !std::isfinite(seconds))
    {
        return false;
    }
    if (std::abs(position.x - cameraX) > 1600 || std::abs(position.z - cameraZ) > 1600)
    {
        return true;
    }
    const auto resident = assetCatalog.residents.find(appearanceId);
    if (appearanceId < -2 || (appearanceId > 0 && resident == assetCatalog.residents.end()))
    {
        return false;
    }
    const auto& appearance = resident != assetCatalog.residents.end() ? resident->second
                             : appearanceId == -1                     ? assetCatalog.orphe
                             : appearanceId == -2                     ? assetCatalog.echo
                                                                      : assetCatalog.player;
    const float scale = height / assetCatalog.characterHeight;
    position.x -= cameraX;
    position.z -= cameraZ;
    return QueueAppearanceClip(appearance, Model(position, {scale, scale, scale}, yaw), clip, seconds, tint);
}

void WorldRenderer::DrawModelAssets(RenderStats& stats, bool batching, bool transparent, bool shadow)
{
    const GLuint shader = shadow ? shadowProgram : program;
    const GLint surface = shadow ? -1 : glGetUniformLocation(shader, "u_Surface");
    glUniform1i(glGetUniformLocation(shader, "u_Skinned"), 1);
    glUniform1i(glGetUniformLocation(shader, "u_FlipUV"), 0);
    glUniform1i(glGetUniformLocation(shader, "u_Poses"), 2);
    glUniform1i(glGetUniformLocation(shader, "u_BaseColor"), 1);
    for (const auto& entry : modelAssets)
    {
        const auto& asset = entry.second;
        bool bound = false;
        for (const auto& part : asset.parts)
        {
            if (part.items[transparent ? 1 : 0].empty())
            {
                continue;
            }
            if (!bound)
            {
                glUniform1i(glGetUniformLocation(shader, "u_Skinned"), asset.usesPose);
                glActiveTexture(GL_TEXTURE2);
                glBindTexture(GL_TEXTURE_2D, asset.poseTexture);
                bound = true;
            }
            glUniform1i(glGetUniformLocation(shader, "u_Textured"), part.mesh.texture != 0);
            glUniform1f(glGetUniformLocation(shader, "u_AlphaCutoff"), part.material.alphaCutoff);
            if (!shadow)
            {
                BindDetail(part.mesh.detail);
                glUniform2f(surface, part.material.roughness, part.material.metallic);
            }
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, part.mesh.texture);
            DrawBatch(part.mesh, part.items[transparent ? 1 : 0], stats, batching);
        }
    }
    glUniform1i(glGetUniformLocation(shader, "u_Textured"), 0);
    glUniform1i(glGetUniformLocation(shader, "u_Skinned"), 0);
    glUniform1i(glGetUniformLocation(shader, "u_FlipUV"), 1);
    glUniform1f(glGetUniformLocation(shader, "u_AlphaCutoff"), .45f);
    if (!shadow)
    {
        BindDetail(0);
        glUniform2f(surface, .75f, 0);
    }
    glActiveTexture(GL_TEXTURE0);
}
