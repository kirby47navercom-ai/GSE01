#include "stdafx.h"
#include "WorldRenderer.h"
#include "CharacterModel.h"
#include "LetterChapter.h"
#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <windows.h>

using namespace World3D;

WorldRenderer::WorldRenderer(const std::filesystem::path& directory, Renderer& owner)
{
    program = LinkShaders(directory, L"WorldLit.vs", L"WorldLit.fs");
    shadowProgram = LinkShaders(directory, L"WorldShadow.vs", L"WorldShadow.fs");
    if (!program || !shadowProgram)
    {
        return;
    }
    const auto cache = [](GLuint shader, Uniforms& uniforms)
    {
        uniforms.Surface = glGetUniformLocation(shader, "u_Surface");
        uniforms.FlipUV = glGetUniformLocation(shader, "u_FlipUV");
        uniforms.AlphaCutoff = glGetUniformLocation(shader, "u_AlphaCutoff");
        uniforms.Skinned = glGetUniformLocation(shader, "u_Skinned");
        uniforms.Poses = glGetUniformLocation(shader, "u_Poses");
        uniforms.Textured = glGetUniformLocation(shader, "u_Textured");
        uniforms.BaseColor = glGetUniformLocation(shader, "u_BaseColor");
        uniforms.Light = glGetUniformLocation(shader, "u_Light");
        uniforms.ViewProjection = glGetUniformLocation(shader, "u_ViewProjection");
        uniforms.ShadowsEnabled = glGetUniformLocation(shader, "u_ShadowsEnabled");
        uniforms.HDR = glGetUniformLocation(shader, "u_HDR");
        uniforms.Dream = glGetUniformLocation(shader, "u_Dream");
        uniforms.Clock = glGetUniformLocation(shader, "u_Clock");
        uniforms.PostalLamps = glGetUniformLocation(shader, "u_PostalLamps[0]");
        uniforms.Detail = glGetUniformLocation(shader, "u_Detail");
        uniforms.Environment = glGetUniformLocation(shader, "u_Environment");
        uniforms.HasEnvironment = glGetUniformLocation(shader, "u_HasEnvironment");
        uniforms.Shadow = glGetUniformLocation(shader, "u_Shadow");
    };
    cache(program, lit);
    cache(shadowProgram, depth);
    std::array<std::vector<Vertex>, 4> vertices;
    const uint32_t counts[] = {36, 288, 1152, 288};
    const auto cachePath = directory.parent_path() / L"Cache" / L"world-primitives-v1.mesh";
    const char* cacheStatus = "disk_hit";
    std::ifstream input(cachePath, std::ios::binary);
    std::string magic;
    bool cached = static_cast<bool>(std::getline(input, magic)) && magic == "WORLD3D_MESH_1";
    for (size_t i = 0; i < 4 && cached; ++i)
    {
        uint32_t count = 0;
        cached = static_cast<bool>(input.read(reinterpret_cast<char*>(&count), sizeof(count))) && count == counts[i];
        if (!cached)
        {
            break;
        }
        vertices[i].resize(count);
        cached = static_cast<bool>(input.read(reinterpret_cast<char*>(vertices[i].data()), count * sizeof(Vertex)));
        for (const auto& p : vertices[i])
        {
            const float normal = Dot(p.normal, p.normal);
            cached = cached && std::isfinite(p.position.x) && std::isfinite(p.position.y) && std::isfinite(p.position.z)
                     && std::abs(p.position.x) <= .501f && std::abs(p.position.y) <= .501f
                     && std::abs(p.position.z) <= .501f && std::isfinite(normal) && normal > .98f && normal < 1.02f;
        }
    }
    cached = cached && input.peek() == std::char_traits<char>::eof();
    input.close();
    if (!cached)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            vertices[i] = Generate(static_cast<Primitive>(i));
        }
        std::error_code error;
        std::filesystem::create_directories(cachePath.parent_path(), error);
        auto temp = cachePath;
        temp += L".tmp";
        std::ofstream output(temp, std::ios::binary | std::ios::trunc);
        output << "WORLD3D_MESH_1\n";
        for (const auto& data : vertices)
        {
            const auto count = static_cast<uint32_t>(data.size());
            output.write(reinterpret_cast<const char*>(&count), sizeof(count));
            output.write(reinterpret_cast<const char*>(data.data()), data.size() * sizeof(Vertex));
        }
        output.close();
        cacheStatus = output && MoveFileExW(temp.c_str(), cachePath.c_str(), MOVEFILE_REPLACE_EXISTING)
                          ? "regenerated_saved"
                          : "regenerated_memory_only";
    }
    std::cout << "[World3D] Mesh cache=" << cacheStatus << " primitives=4 shadow=1024 instancing=4096\n";
    glGenBuffers(1, &instances);
    for (size_t i = 0; i < meshes.size(); ++i)
    {
        auto& mesh = meshes[i];
        mesh.count = static_cast<GLsizei>(vertices[i].size());
        glGenVertexArrays(1, &mesh.vao);
        glGenBuffers(1, &mesh.vbo);
        glBindVertexArray(mesh.vao);
        glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices[i].size() * sizeof(Vertex), vertices[i].data(), GL_STATIC_DRAW);
        GLint bytes = 0;
        glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
        if (!mesh.vao || !mesh.vbo || bytes != vertices[i].size() * sizeof(Vertex))
        {
            mesh.count = 0;
            std::cerr << "[World3D] Mesh upload failed: " << i << '\n';
            return;
        }
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(
            1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
        glBindBuffer(GL_ARRAY_BUFFER, instances);
        for (GLuint column = 0; column < 4; ++column)
        {
            glEnableVertexAttribArray(2 + column);
            glVertexAttribPointer(
                2 + column, 4, GL_FLOAT, GL_FALSE, sizeof(Item), reinterpret_cast<void*>(column * 4 * sizeof(float)));
            glVertexAttribDivisor(2 + column, 1);
        }
        glEnableVertexAttribArray(6);
        glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, sizeof(Item), reinterpret_cast<void*>(offsetof(Item, color)));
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
        glVertexAttribPointer(11, 4, GL_FLOAT, GL_FALSE, sizeof(Item),
            reinterpret_cast<void*>(offsetof(Item, animation)));
        glVertexAttribDivisor(11, 1);
    }
    for (auto& batch : batches)
    {
        batch.reserve(4096);
    }
    glGenTextures(1, &shadowTexture);
    glBindTexture(GL_TEXTURE_2D, shadowTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 1024, 1024, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &shadowFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTexture, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "[World3D] Incomplete shadow target.\n";
        glDeleteFramebuffers(1, &shadowFbo);
        shadowFbo = 0;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    const auto modelDir = directory.parent_path() / L"Assets" / L"Models";
    detailEnabled = glGetUniformLocation(program, "u_HasDetail");
    streetReflection = owner.LoadSprite(modelDir / L"street-reflection.png", false).texture;
    if (streetReflection)
    {
        glBindTexture(GL_TEXTURE_2D, streetReflection);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    }
    for (const char* name : {"asphalt_04", "concrete_pavement", "brushed_concrete", "metal_plate",
             "oak_wood_planks", "denim_fabric", "brown_leather", "bark_brown_01", "faux_fur_geometric"})
    {
        const GLuint texture = owner.LoadSprite(modelDir / ("detail-" + std::string(name) + ".png"), false).texture;
        detailMaps.emplace(name, texture);
        if (texture)
        {
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        }
    }
    LoadCharacters(directory.parent_path() / L"Assets" / L"Models", owner);
    LoadModelAssets(directory.parent_path() / L"Assets" / L"Models", owner);
}

WorldRenderer::~WorldRenderer()
{
    for (auto& entry : modelAssets) ReleaseModelAsset(entry.second);
    for (const auto& model : characters)
    {
        for (const auto& mesh : model)
        {
            glDeleteVertexArrays(1, &mesh.vao);
            glDeleteBuffers(1, &mesh.vbo);
            glDeleteBuffers(1, &mesh.skinVbo);
        }
    }
    for (auto& mesh : meshes)
    {
        glDeleteVertexArrays(1, &mesh.vao);
        glDeleteBuffers(1, &mesh.vbo);
    }
    glDeleteBuffers(1, &instances);
    glDeleteTextures(1, &shadowTexture);
    glDeleteTextures(2, poseTextures.data());
    glDeleteFramebuffers(1, &shadowFbo);
    glDeleteProgram(program);
    glDeleteProgram(shadowProgram);
}

void WorldRenderer::LoadCharacters(const std::filesystem::path& directory, Renderer& owner)
{
    const wchar_t* names[] = {L"female.model", L"male.model", L"hotel.model"};
    for (size_t sex = 0; sex < 3; ++sex)
    {
        std::vector<ModelPart> parts;
        if (!LoadCharacterModel(directory / names[sex], parts))
        {
            std::cerr << "[World3D] Invalid character model: " << sex << '\n';
            return;
        }
        CharacterRig rig;
        if (sex < 2)
        {
            if (!LoadCharacterRig(directory / (sex == 0 ? L"female" : L"male"), parts, rig))
            {
                std::cerr << "[Animation] Invalid model rig/weights: " << sex << '\n';
                return;
            }
            GLint limit = 0;
            glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
            if (rig.bones * 4 > static_cast<uint32_t>(limit))
            {
                return;
            }
            glGenTextures(1, &poseTextures[sex]);
            glBindTexture(GL_TEXTURE_2D, poseTextures[sex]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, rig.bones * 4, 24, 0, GL_RGBA, GL_FLOAT, rig.poses.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            GLint uploaded = 0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &uploaded);
            if (uploaded != rig.bones * 4)
            {
                return;
            }
            std::cout << "[Animation] GPU palette=" << sex << " bones=" << rig.bones << " frames=24\n";
        }
        V3 low{2, 2, 2}, high{-2, -2, -2};
        size_t partIndex = 0;
        for (const auto& part : parts)
        {
            for (const auto& vertex : part.vertices)
            {
                low.x = std::min(low.x, vertex.position.x);
                low.y = std::min(low.y, vertex.position.y);
                low.z = std::min(low.z, vertex.position.z);
                high.x = std::max(high.x, vertex.position.x);
                high.y = std::max(high.y, vertex.position.y);
                high.z = std::max(high.z, vertex.position.z);
            }
            characters[sex].emplace_back();
            auto& mesh = characters[sex].back();
            if (part.texture == "hotel-02.png")
            {
                mesh.roughness = .37f;
                mesh.metallic = .88f;
            }
            else if (part.texture == "hotel-03.png" || part.texture == "female-05.png" || part.texture == "male-02.png")
                mesh.roughness = .18f;
            if (sex == 2 && part.texture != "hotel-03.png")
                mesh.detail = detailMaps.at(part.texture == "hotel-02.png" || part.texture == "hotel-04.png"
                    ? "metal_plate" : "brushed_concrete");
            else if (part.texture == "male-10.png" || part.texture == "female-10.png" || part.texture == "male-11.png")
                mesh.detail = detailMaps.at("denim_fabric");
            mesh.count = static_cast<GLsizei>(part.vertices.size());
            if (!part.texture.empty())
            {
                mesh.texture = owner.LoadSprite(directory / part.texture, false).texture;
                if (!mesh.texture)
                {
                    std::wcerr << L"[World3D] Model texture upload failed: " << (directory / part.texture).wstring()
                               << '\n';
                    return;
                }
            }
            glGenVertexArrays(1, &mesh.vao);
            glGenBuffers(1, &mesh.vbo);
            glBindVertexArray(mesh.vao);
            glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
            glBufferData(
                GL_ARRAY_BUFFER, part.vertices.size() * sizeof(ModelVertex), part.vertices.data(), GL_STATIC_DRAW);
            GLint bytes = 0;
            glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
            if (!mesh.vao || !mesh.vbo || bytes != part.vertices.size() * sizeof(ModelVertex))
            {
                return;
            }
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ModelVertex), nullptr);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(
                1, 3, GL_FLOAT, GL_FALSE, sizeof(ModelVertex), reinterpret_cast<void*>(offsetof(ModelVertex, normal)));
            glEnableVertexAttribArray(8);
            glVertexAttribPointer(
                8, 2, GL_FLOAT, GL_FALSE, sizeof(ModelVertex), reinterpret_cast<void*>(offsetof(ModelVertex, u)));
            if (sex < 2)
            {
                const auto& weights = rig.skin[partIndex];
                glGenBuffers(1, &mesh.skinVbo);
                glBindBuffer(GL_ARRAY_BUFFER, mesh.skinVbo);
                glBufferData(GL_ARRAY_BUFFER, weights.size() * sizeof(SkinVertex), weights.data(), GL_STATIC_DRAW);
                glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
                if (!mesh.skinVbo || bytes != weights.size() * sizeof(SkinVertex))
                {
                    return;
                }
                glEnableVertexAttribArray(9);
                glVertexAttribPointer(9, 4, GL_FLOAT, GL_FALSE, sizeof(SkinVertex), nullptr);
                glEnableVertexAttribArray(10);
                glVertexAttribPointer(10,
                    4,
                    GL_FLOAT,
                    GL_FALSE,
                    sizeof(SkinVertex),
                    reinterpret_cast<void*>(offsetof(SkinVertex, weights)));
            }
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
            ++partIndex;
        }
        modelSize[sex] = high - low;
        if (modelSize[sex].x <= 0 || modelSize[sex].y <= 0 || modelSize[sex].z <= 0)
        {
            return;
        }
        std::cout << "[World3D] Reference model=" << sex << " parts=" << parts.size()
                  << " cached, instanced per actor\n";
    }
    for (auto& batch : people)
    {
        batch.reserve(128);
    }
    charactersReady = true;
}

void WorldRenderer::DrawPeople(RenderStats& stats, bool batching, bool transparent, bool shadow)
{
    const auto& uniform = shadow ? depth : lit;
    const GLint surface = shadow ? -1 : uniform.Surface;
    glUniform1i(uniform.FlipUV, 1);
    glUniform1f(uniform.AlphaCutoff, .45f);
    for (size_t sex = 0; sex < 3; ++sex)
    {
        const auto& visible = people[sex + (transparent ? 3 : 0)];
        if (visible.empty()) continue;
        glUniform1i(uniform.Skinned, sex < 2);
        glUniform1i(uniform.Poses, 2);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, sex < 2 ? poseTextures[sex] : 0);
        for (const auto& mesh : characters[sex])
        {
            if (!shadow)
            {
                BindDetail(mesh.detail);
                glUniform2f(surface, mesh.roughness, mesh.metallic);
            }
            glUniform1i(uniform.Textured, mesh.texture != 0);
            glUniform1i(uniform.BaseColor, 1);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, mesh.texture);
            DrawBatch(mesh, visible, stats, batching);
        }
    }
    glUniform1i(uniform.Textured, 0);
    glUniform1i(uniform.Skinned, 0);
    if (!shadow)
    {
        BindDetail(0);
        glUniform2f(surface, .75f, 0);
    }
    glActiveTexture(GL_TEXTURE0);
}

bool WorldRenderer::Ready() const
{
    return program && shadowProgram && instances && shadowFbo && (charactersReady || modularCharactersReady)
           && std::all_of(meshes.begin(),
               meshes.end(),
               [](const Mesh& mesh)
               {
                   return mesh.vao && mesh.vbo && mesh.count > 0;
               });
}

void WorldRenderer::Begin(float x, float z, float clock, bool dream)
{
    cameraX = x;
    cameraZ = z;
    worldClock = clock;
    dreamWorld = dream;
    for (auto& data : people)
    {
        data.clear();
    }
    for (auto& data : batches)
    {
        data.clear();
    }
    for (auto& asset : modelAssets)
        for (auto& part : asset.second.parts)
            for (auto& items : part.items) items.clear();
}

void WorldRenderer::Add(Primitive kind, const M4& model, Color color)
{
    batches[static_cast<size_t>(kind) + (color.a < .95f ? 4 : 0)].push_back({model, color});
}

void WorldRenderer::Shape(Primitive kind, V3 center, V3 size, Color color, float yaw, float pitch)
{
    if (size.x <= 0 || size.y <= 0 || size.z <= 0)
    {
        return;
    }
    center.x -= cameraX;
    center.z -= cameraZ;
    if (std::abs(center.x) > 2200 || std::abs(center.z) > 2200)
    {
        return;
    }
    Add(kind, Model(center, size, yaw, pitch), color);
}

void WorldRenderer::ProjectRing(float x, float z, float radius, float width, Color color, float progress)
{
    if (radius <= 0 || width <= 0)
        return;
    const float extent = radius + width * 2;
    batches[static_cast<size_t>(Primitive::Box) + 4].push_back({
        Model({x-cameraX,2.6f,z-cameraZ},{extent*2,.02f,extent*2},0), color,
        {radius/extent,width/extent,progress,-1}});
}

void WorldRenderer::Beam(V3 a, V3 b, float width, Color color)
{
    a.x -= cameraX;
    a.z -= cameraZ;
    b.x -= cameraX;
    b.z -= cameraZ;
    const V3 delta = b - a;
    const float length = std::sqrt(Dot(delta, delta));
    if (length < .01f || width <= 0)
    {
        return;
    }
    const V3 y = Unit(delta), x = Unit(Cross(y, std::abs(y.z) < .9f ? V3{0, 0, 1} : V3{1, 0, 0})), z = Cross(x, y);
    const V3 center = (a + b) * .5f;
    M4 model;
    model.v = {x.x * width,
        x.y * width,
        x.z * width,
        0,
        y.x * length,
        y.y * length,
        y.z * length,
        0,
        z.x * width,
        z.y * width,
        z.z * width,
        0,
        center.x,
        center.y,
        center.z,
        1};
    Add(Primitive::Cylinder, model, color);
}

void WorldRenderer::Human(float x,
    float z,
    float height,
    float facingX,
    float facingZ,
    float phase,
    Color coat,
    bool female,
    CharacterClip clip,
    int appearanceId)
{
    if (std::abs(x - cameraX) > 1600 || std::abs(z - cameraZ) > 1600)
    {
        return;
    }
    // Covers the whole animated body and its ground shadow under the directional light.
    if (OutsideView(view, {x-cameraX, height*.5f, z-cameraZ}, {height*2, height, height*2}))
        return;
    const auto resident = assetCatalog.residents.find(appearanceId);
    const auto& appearance = resident != assetCatalog.residents.end() ? resident->second
        : appearanceId == -1 ? assetCatalog.orphe : appearanceId == -2 ? assetCatalog.echo : assetCatalog.player;
    const float flash = coat.r > .8f && coat.g > .8f ? 1.4f : 1.f;
    if (QueueAppearance(appearance, x, z, height, facingX, facingZ, phase, {flash, flash, flash, coat.a}, clip)) return;
    if (!charactersReady) return;
    const size_t sex = female ? 0 : 1;
    const float yaw = CharacterYaw({facingX, facingZ});
    // Reference mesh keeps face/skin colors; role tint only lightly shifts the palette.
    const Color tint{.82f + coat.r * .18f, .82f + coat.g * .18f, .82f + coat.b * .18f, coat.a};
    people[sex + (coat.a < .95f ? 3 : 0)].push_back(
        {Model({x - cameraX, 0, z - cameraZ}, {height, height, height}, yaw), tint, CharacterFrames(clip, phase)});
}

void WorldRenderer::Building(float x, float z, float width, float depth, float height, Color color, const std::string& id, float yaw)
{
    if (std::abs(x - cameraX) > 2200 || std::abs(z - cameraZ) > 2200)
    {
        return;
    }
    const float footprint = .5f * (width + depth) + height;
    if (OutsideView(view, {x-cameraX, height*.5f, z-cameraZ}, {footprint,height,footprint}))
        return;
    const auto imported = modelAssets.find(id);
    if (imported != modelAssets.end())
    {
        auto& asset = imported->second;
        const V3 bounds = asset.high - asset.low;
        if (bounds.x > .0001f && bounds.y > .0001f && bounds.z > .0001f)
        {
            const M4 transform = Model({x - cameraX, 0, z - cameraZ}, {width / bounds.x, height / bounds.y, depth / bounds.z}, yaw)
                * Model({-(asset.high.x + asset.low.x) * .5f, -asset.low.y, -(asset.high.z + asset.low.z) * .5f}, {1, 1, 1});
            for (auto& part : asset.parts) QueueAssetPart(part, transform, {0, 0, 0, 1}, color);
            return;
        }
    }
    if (!charactersReady) return;
    const V3 size = modelSize[2];
    people[color.a < .95f ? 5 : 2].push_back(
        {Model({x - cameraX, 0, z - cameraZ}, {width / size.x, height, depth / size.z}, yaw), color});
}

Point WorldRenderer::Project(float x, float z, float height) const
{
    const V3 projected = World3D::Project(view, {x - cameraX, height, z - cameraZ});
    if (projected.z < -1 || projected.z > 1)
    {
        return {99999, 99999};
    }
    return {(projected.x + 1) * 640, (1 - projected.y) * 360};
}

void WorldRenderer::DrawBatch(const Mesh& mesh, const std::vector<Item>& data, RenderStats& stats, bool batching)
{
    if (data.empty())
    {
        return;
    }
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, instances);
    const size_t capacity = batching ? 4096 : 1;
    for (size_t offset = 0; offset < data.size(); offset += capacity)
    {
        const size_t count = std::min(capacity, data.size() - offset);
        glBufferData(GL_ARRAY_BUFFER, count * sizeof(Item), data.data() + offset, GL_STREAM_DRAW);
        if (mesh.indexBuffer)
            glDrawElementsInstanced(GL_TRIANGLES, mesh.count, GL_UNSIGNED_INT, nullptr, static_cast<GLsizei>(count));
        else
            glDrawArraysInstanced(GL_TRIANGLES, 0, mesh.count, static_cast<GLsizei>(count));
        ++stats.worldCalls;
        stats.instances += count;
        stats.triangles += count * mesh.count / 3;
        stats.uploadBytes += count * sizeof(Item);
        stats.maxBatch = std::max(stats.maxBatch, count);
        if (!batching)
        {
            ++stats.immediateFlushes;
        }
        else if (offset)
        {
            ++stats.capacityBreaks;
        }
        else
        {
            ++stats.explicitFlushes;
        }
    }
}

void WorldRenderer::Draw(RenderStats& stats, bool batching, bool hdr, bool performanceMode, const GLuint* timestamps)
{
    GLint target = 0, viewport[4]{};
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &target);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    if (timestamps) glQueryCounter(timestamps[0], GL_TIMESTAMP);
    if (!performanceMode)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
        glViewport(0, 0, 1024, 1024);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUseProgram(shadowProgram);
        glUniform1i(depth.Textured, 0);
        glUniformMatrix4fv(depth.Light, 1, GL_FALSE, light.v.data());
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2, 4);
        const size_t beforeShadow = stats.worldCalls;
        DrawPeople(stats, batching, false, true);
        DrawModelAssets(stats, batching, false, true);
        for (size_t i = 0; i < 4; ++i)
        {
            DrawBatch(meshes[i], batches[i], stats, batching);
        }
        glDisable(GL_POLYGON_OFFSET_FILL);
        stats.shadowCalls = stats.worldCalls - beforeShadow;
        glBindFramebuffer(GL_FRAMEBUFFER, target);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    }
    if (timestamps) glQueryCounter(timestamps[1], GL_TIMESTAMP);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(program);
    glUniformMatrix4fv(lit.ViewProjection, 1, GL_FALSE, view.v.data());
    glUniformMatrix4fv(lit.Light, 1, GL_FALSE, light.v.data());
    glUniform1i(lit.ShadowsEnabled, !performanceMode);
    glUniform1i(lit.HDR, hdr);
    glUniform1i(lit.Dream, dreamWorld);
    glUniform1f(lit.Clock, worldClock);
    const GLfloat lamps[] = {LetterChapter::Sender.x - cameraX, LetterChapter::Sender.y - cameraZ,
        LetterChapter::Shop.x - cameraX, LetterChapter::Shop.y - cameraZ,
        LetterChapter::Night.x - cameraX, LetterChapter::Night.y - cameraZ};
    glUniform2fv(lit.PostalLamps, 3, lamps);
    glUniform1i(lit.Detail, 3);
    glUniform1i(lit.Environment, 4);
    glUniform1i(lit.HasEnvironment, streetReflection != 0 && !performanceMode);
    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D, streetReflection);
    glUniform2f(lit.Surface, .75f, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shadowTexture);
    glUniform1i(lit.Shadow, 0);
    glUniform1i(lit.BaseColor, 1);
    glUniform1i(lit.Textured, 0);
    for (size_t i = 0; i < 4; ++i)
    {
        DrawBatch(meshes[i], batches[i], stats, batching);
    }
    DrawPeople(stats, batching, false, false);
    DrawModelAssets(stats, batching, false, false);
    glUniform1i(lit.Textured, 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for (size_t i = 0; i < 4; ++i)
    {
        DrawBatch(meshes[i], batches[i + 4], stats, batching);
    }
    glDepthMask(GL_FALSE);
    DrawPeople(stats, batching, true, false);
    DrawModelAssets(stats, batching, true, false);
    glDepthMask(GL_TRUE);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_DEPTH_TEST);
}
