#include "stdafx.h"
#include "Renderer.h"
#include "WorldRenderer.h"
#include "TextureRegion.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <iterator>
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

namespace
{
    GLuint Compile(GLenum type, const std::filesystem::path& path)
    {
        std::ifstream stream(path);
        if (!stream)
        {
            std::wcerr << L"Cannot open shader: " << path.wstring() << L"\n";
            return 0;
        }
        const std::string source((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        const char* data = source.c_str();
        GLuint shader = glCreateShader(type);
        if (!shader)
        {
            return 0;
        }
        glShaderSource(shader, 1, &data, nullptr);
        glCompileShader(shader);
        GLint success = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            char log[4096] = {};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            std::wcerr << L"Shader compilation failed: " << path.wstring() << L"\n";
            std::cerr << log << "\n";
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }

    GLuint Link(const std::filesystem::path& directory, const wchar_t* vertex, const wchar_t* fragment)
    {
        GLuint program = 0;
        const GLuint vs = Compile(GL_VERTEX_SHADER, directory / vertex);
        const GLuint fs = Compile(GL_FRAGMENT_SHADER, directory / fragment);
        if (vs && fs)
        {
            program = glCreateProgram();
            if (program)
            {
                glAttachShader(program, vs);
                glAttachShader(program, fs);
                glLinkProgram(program);
                GLint success = 0;
                glGetProgramiv(program, GL_LINK_STATUS, &success);
                if (!success)
                {
                    char log[4096] = {};
                    glGetProgramInfoLog(program, sizeof(log), nullptr, log);
                    std::wcerr << L"Shader link failed: " << (directory / vertex).wstring() << L" + "
                               << (directory / fragment).wstring() << L"\n";
                    std::cerr << log << "\n";
                    glDeleteProgram(program);
                    program = 0;
                }
            }
        }
        if (vs)
        {
            glDeleteShader(vs);
        }
        if (fs)
        {
            glDeleteShader(fs);
        }
        return program;
    }
}

GLuint LinkShaders(const std::filesystem::path& directory, const wchar_t* vertex, const wchar_t* fragment)
{
    return Link(directory, vertex, fragment);
}

Renderer::Renderer(const std::filesystem::path& directory)
{
    program = Link(directory, L"SolidRect.vs", L"SolidRect.fs");
    if (!program)
    {
        return;
    }
    glGenBuffers(1, &instanceVbo);
    if (!instanceVbo)
    {
        return;
    }
    const std::array<Point, 6> canonical = {{{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}}};
    auto quad = canonical;
    const auto cacheDirectory = directory.parent_path() / L"Cache";
    const auto cachePath = cacheDirectory / L"unit-quad-v1.mesh";
    std::ifstream cache(cachePath);
    std::string magic;
    bool valid = static_cast<bool>(cache >> magic) && magic == "UNIT_QUAD_V1";
    for (size_t i = 0; valid && i < quad.size(); ++i)
    {
        valid = static_cast<bool>(cache >> quad[i].x >> quad[i].y) && quad[i].x == canonical[i].x
                && quad[i].y == canonical[i].y;
    }
    if (valid)
    {
        cache >> std::ws;
        valid = cache.eof();
    }
    cache.close();
    meshCacheStatus = valid ? "disk_hit" : "regenerated";
    if (!valid)
    {
        quad = canonical;
        std::error_code error;
        std::filesystem::create_directories(cacheDirectory, error);
        std::ofstream output(cachePath, std::ios::trunc);
        output << "UNIT_QUAD_V1\n";
        for (const auto& point : quad)
        {
            output << point.x << ' ' << point.y << '\n';
        }
        output.flush();
        meshCacheStatus = output ? "regenerated_saved" : "regenerated_memory_only";
    }
    if (!CreateMesh(meshes[0], quad.data(), static_cast<GLsizei>(quad.size())))
    {
        std::cerr << "Cached mesh initialization failed.\n";
        return;
    }
    glUseProgram(program);
    textured = glGetUniformLocation(program, "u_Textured");
    sceneUniform = glGetUniformLocation(program, "u_ScenePass");
    emissionUniform = glGetUniformLocation(program, "u_Emission");
    glUniform1i(glGetUniformLocation(program, "u_Texture"), 0);
    instances.reserve(4096);

    postProgram = Link(directory, L"Fullscreen.vs", L"PostComposite.fs");
    filterProgram = Link(directory, L"Fullscreen.vs", L"PostFilter.fs");
    glGenVertexArrays(1, &postVao);
    postReady =
        postProgram && filterProgram && postVao && CreateTarget(sceneFbo, sceneTexture, 1280, 720)
        && CreateTarget(bloomFbo[0], bloomTexture[0], 640, 360) && CreateTarget(bloomFbo[1], bloomTexture[1], 640, 360)
        && CreateTarget(blurFbo[0], blurTexture[0], 640, 360) && CreateTarget(blurFbo[1], blurTexture[1], 640, 360);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!postReady)
    {
        std::cerr << "Post processing unavailable: using direct rendering.\n";
    }
    world = std::make_unique<WorldRenderer>(directory, *this);
    if (world->Ready())
    {
        stats.meshCreates += world->MeshCount();
    }
}

Renderer::~Renderer()
{
    if (timestamps[0]) glDeleteQueries(5, timestamps);
    world.reset();
    glDeleteRenderbuffers(1, &sceneDepth);
    for (const auto& entry : textCache)
    {
        glDeleteTextures(1, &entry.second.texture);
    }
    for (const auto& entry : sprites)
    {
        glDeleteTextures(1, &entry.second.texture);
    }
    glDeleteTextures(1, &sceneTexture);
    glDeleteTextures(2, bloomTexture);
    glDeleteTextures(2, blurTexture);
    glDeleteFramebuffers(1, &sceneFbo);
    glDeleteFramebuffers(2, bloomFbo);
    glDeleteFramebuffers(2, blurFbo);
    if (postProgram)
    {
        glDeleteProgram(postProgram);
    }
    if (filterProgram)
    {
        glDeleteProgram(filterProgram);
    }
    if (postVao)
    {
        glDeleteVertexArrays(1, &postVao);
    }
    for (const auto& mesh : meshes)
    {
        glDeleteBuffers(1, &mesh.vbo);
        glDeleteVertexArrays(1, &mesh.vao);
    }
    if (instanceVbo)
    {
        glDeleteBuffers(1, &instanceVbo);
    }
    if (program)
    {
        glDeleteProgram(program);
    }
}

bool Renderer::Is3DReady() const
{
    return world && world->Ready();
}

void Renderer::BeginWorld3D(float x, float z, float clock, bool dream)
{
    Flush();
    if (!Is3DReady())
    {
        return;
    }
    if (scenePass)
    {
        if (!sceneDepth)
        {
            glGenRenderbuffers(1, &sceneDepth);
        }
        // Re-attaching and validating every frame forced a driver framebuffer revalidation;
        // only a resized depth buffer or a recreated scene target needs it.
        const bool resized = depthW != sceneW || depthH != sceneH;
        if (resized)
        {
            glBindRenderbuffer(GL_RENDERBUFFER, sceneDepth);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, sceneW, sceneH);
            depthW = sceneW;
            depthH = sceneH;
        }
        const bool attach = resized || depthFramebuffer != sceneFbo;
        if (attach)
        {
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, sceneDepth);
            depthFramebuffer = sceneFbo;
        }
        if (attach && glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            depthFramebuffer = 0;
            std::cerr << "[World3D] HDR depth attachment failed; direct rendering enabled.\n";
            scenePass = false;
            post.enabled = false;
            glBindFramebuffer(GL_FRAMEBUFFER, outputFramebuffer);
            glViewport(viewportX, viewportY, viewportW, viewportH);
        }
    }
    world->Begin(x, z, clock, dream);
    worldActive = true;
}

void Renderer::EndWorld3D()
{
    if (worldActive)
    {
        world->Draw(stats, batching, scenePass, performanceMode, samplingGpu ? timestamps : nullptr);
        if (samplingGpu) glQueryCounter(timestamps[2], GL_TIMESTAMP);
    }
    worldActive = false;
}

Point Renderer::Project3D(float x, float z, float height) const
{
    return world->Project(x, z, height);
}

void Renderer::Shape3D(
    World3D::Primitive kind, World3D::V3 center, World3D::V3 size, Color color, float yaw, float pitch)
{
    if (worldActive)
    {
        world->Shape(kind, center, size, color, yaw, pitch);
    }
}

void Renderer::ProjectRing3D(float x, float z, float radius, float width, Color color, float progress)
{
    if (worldActive)
        world->ProjectRing(x,z,radius,width,color,progress);
}

void Renderer::Beam3D(World3D::V3 a, World3D::V3 b, float width, Color color)
{
    if (worldActive)
    {
        world->Beam(a, b, width, color);
    }
}

void Renderer::Human3D(float x,
    float z,
    float height,
    float facingX,
    float facingZ,
    float phase,
    Color color,
    bool female,
    CharacterClip clip,
    int appearanceId)
{
    if (worldActive)
    {
        world->Human(x, z, height, facingX, facingZ, phase, color, female, clip, appearanceId);
    }
}

void Renderer::Building3D(float x, float z, float width, float depth, float height, Color color, const std::string& asset, float yaw)
{
    if (worldActive)
    {
        world->Building(x, z, width, depth, height, color, asset, yaw);
    }
}

bool Renderer::Model3D(const std::string& asset, World3D::V3 position, World3D::V3 scale, float yaw,
    const std::string& clip, float seconds, Color tint, float travelled)
{
    return worldActive && world->ModelAsset(asset, position, scale, yaw, clip, seconds, tint, travelled);
}

bool Renderer::Character3D(int appearanceId, World3D::V3 position, float height, float yaw,
    const std::string& clip, float seconds, Color tint)
{
    return worldActive && world->CharacterAsset(appearanceId, position, height, yaw, clip, seconds, tint);
}

bool Renderer::CreateMesh(Mesh& mesh, const Point* points, GLsizei count)
{
    ++stats.meshCreates;
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    if (!mesh.vao || !mesh.vbo)
    {
        return false;
    }
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(Point), points, GL_STATIC_DRAW);
    GLint bytes = 0;
    glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
    if (bytes != count * sizeof(Point))
    {
        return false;
    }
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Point), nullptr);

    // Geometry stays in the mesh VBO. Only per-draw corners, tint and UV flip are streamed.
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo);
    const size_t offsets[] = {offsetof(Instance, a),
        offsetof(Instance, b),
        offsetof(Instance, c),
        offsetof(Instance, d),
        offsetof(Instance, color),
        offsetof(Instance, color) + offsetof(Color, emission),
        offsetof(Instance, flip),
        offsetof(Instance, shape)};
    for (GLuint i = 0; i < 8; ++i)
    {
        const GLint components = i < 4 ? 2 : i == 4 ? 4 : 1;
        glEnableVertexAttribArray(i + 1);
        glVertexAttribPointer(
            i + 1, components, GL_FLOAT, GL_FALSE, sizeof(Instance), reinterpret_cast<void*>(offsets[i]));
        glVertexAttribDivisor(i + 1, 1);
    }
    mesh.count = count;
    return true;
}

bool Renderer::CreateTarget(GLuint& fbo, GLuint& texture, int w, int h)
{
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "Incomplete HDR framebuffer: " << status << "\n";
    }
    return fbo && texture && status == GL_FRAMEBUFFER_COMPLETE;
}

void Renderer::ResizeTargets(int width, int height)
{
    if (!postReady || (sceneW == width && sceneH == height))
    {
        return;
    }
    Flush();
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    if (limit <= 0)
    {
        return;
    }
    const float ratio = std::min(1.f, static_cast<float>(limit) / std::max(width, height));
    width = std::max(1, static_cast<int>(width * ratio));
    height = std::max(1, static_cast<int>(height * ratio));
    GLuint fbos[5] = {}, textures[5] = {};
    bool ready = true;
    for (int i = 0; i < 5 && ready; ++i)
    {
        ready = CreateTarget(
            fbos[i], textures[i], i ? std::max(1, width / 2) : width, i ? std::max(1, height / 2) : height);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (ready)
    {
        std::swap(sceneFbo, fbos[0]);
        std::swap(sceneTexture, textures[0]);
        for (int i = 0; i < 2; ++i)
        {
            std::swap(bloomFbo[i], fbos[i + 1]);
            std::swap(bloomTexture[i], textures[i + 1]);
            std::swap(blurFbo[i], fbos[i + 3]);
            std::swap(blurTexture[i], textures[i + 3]);
        }
        sceneW = width;
        sceneH = height;
        filterW = std::max(1, width / 2);
        filterH = std::max(1, height / 2);
        std::cout << "[Render] HDR target=" << sceneW << 'x' << sceneH << " text_scale=" << textScale << '\n';
    }
    else
    {
        std::cerr << "HDR resize failed; retaining previous render targets.\n";
    }
    glDeleteTextures(5, textures);
    glDeleteFramebuffers(5, fbos);
}

void Renderer::PostPass(GLuint destination, GLuint source, int mode, float dx, float dy)
{
    glBindFramebuffer(GL_FRAMEBUFFER, destination);
    glViewport(0, 0, filterW, filterH);
    glUseProgram(filterProgram);
    glUniform1i(glGetUniformLocation(filterProgram, "u_Source"), 0);
    glUniform1i(glGetUniformLocation(filterProgram, "u_Mode"), mode);
    glUniform2f(glGetUniformLocation(filterProgram, "u_Direction"), dx, dy);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source);
    glBindVertexArray(postVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    ++stats.postCalls;
    ++stats.triangles;
}

void Renderer::EndScene()
{
    EndWorld3D();
    Flush();
    uiPass = true;
    if (samplingGpu)
    {
        glQueryCounter(timestamps[3], GL_TIMESTAMP);
        pendingGpuFrame = profileFrame;
        if (!scenePass) glQueryCounter(timestamps[4], GL_TIMESTAMP);
    }
    if (!scenePass)
    {
        return;
    }
    glDisable(GL_BLEND);
    // The two chains never read from their current destination (no framebuffer feedback).
    if (post.bloom)
    {
        PostPass(bloomFbo[0], sceneTexture, 0);
        // Two blur pairs with increasing radii approximate the old three-pair halo.
        for (float radius : {1.5f, 3.f})
        {
            PostPass(bloomFbo[1], bloomTexture[0], 1, radius, 0);
            PostPass(bloomFbo[0], bloomTexture[1], 1, 0, radius);
        }
    }
    if (post.edgeBlur)
    {
        PostPass(blurFbo[0], sceneTexture, 2);
        PostPass(blurFbo[1], blurTexture[0], 1, 2, 0);
        PostPass(blurFbo[0], blurTexture[1], 1, 0, 2);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, outputFramebuffer);
    glViewport(viewportX, viewportY, viewportW, viewportH);
    glUseProgram(postProgram);
    glUniform1i(glGetUniformLocation(postProgram, "u_Scene"), 0);
    glUniform1i(glGetUniformLocation(postProgram, "u_Bloom"), 1);
    glUniform1i(glGetUniformLocation(postProgram, "u_Blur"), 2);
    glUniform1f(glGetUniformLocation(postProgram, "u_Exposure"), std::clamp(post.exposure, .25f, 3.f));
    glUniform1f(glGetUniformLocation(postProgram, "u_BloomStrength"),
        post.bloom ? std::clamp(post.bloomStrength, 0.f, 2.f) : 0);
    glUniform1f(glGetUniformLocation(postProgram, "u_VignetteStrength"),
        post.vignette ? std::clamp(post.vignetteStrength, 0.f, .85f) : 0);
    glUniform1f(glGetUniformLocation(postProgram, "u_Hurt"), std::clamp(post.hurt, 0.f, 1.f));
    glUniform1f(glGetUniformLocation(postProgram, "u_BlurStrength"),
        post.edgeBlur ? std::clamp(post.blurStrength, 0.f, 1.f) : 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneTexture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomTexture[0]);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, blurTexture[0]);
    glBindVertexArray(postVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    ++stats.postCalls;
    ++stats.triangles;
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (samplingGpu) glQueryCounter(timestamps[4], GL_TIMESTAMP);
    scenePass = false; // Subsequent HUD/text rendering stays in display-referred sRGB.
}

bool Renderer::CheckBloom()
{
    if (!postReady)
    {
        std::cerr << "Bloom check FAILED: post processing unavailable.\n";
        return false;
    }
    const PostSettings saved = post;
    post = PostSettings{};
    post.vignette = false;
    post.edgeBlur = false;
    post.exposure = 1;
    post.bloomStrength = .45f;
    const auto blue = [](int x, int y)
    {
        float rgba[4] = {};
        glReadPixels(x, y, 1, 1, GL_RGBA, GL_FLOAT, rgba);
        return rgba[2];
    };

    struct Sample
    {
        float hdr, halo, core;
    };

    const auto draw = [&](bool bloom, bool covered) -> Sample
    {
        post.bloom = bloom;
        Begin({0, 0, 0, 1});
        Rect(632, 352, 16, 16, {.2f, .8f, 1, 1, 4});
        if (covered)
        {
            Rect(632, 352, 16, 16, {0, 0, 0, 1});
        }
        Flush();
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        const float hdr = blue(640, 360);
        EndScene();
        glReadBuffer(GL_BACK);
        return {hdr, blue(656, 360), blue(640, 360)};
    };
    const Sample on = draw(true, false), off = draw(false, false), hidden = draw(true, true);

    // A single HDR=2 pixel becomes 0.5 if averaged first, losing the entire light.
    // Extracting first preserves brightPass(2)/4 = 0.25 in the half-size target.
    Begin({0, 0, 0, 1});
    Rect(640, 360, 1, 1, {0, 0, 1, 1, 1});
    Flush();
    glDisable(GL_BLEND);
    PostPass(bloomFbo[0], sceneTexture, 0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    const float thin = blue(320, 179);
    EndScene();

    // HUD is drawn after the composite; even tagged colors must not emit here.
    Begin({0, 0, 0, 1});
    EndScene();
    Rect(632, 352, 16, 16, {0, 0, .4f, 1, 4});
    Flush();
    glReadBuffer(GL_BACK);
    const float ui = blue(640, 360), uiHalo = blue(656, 360);
    const GLenum error = glGetError();
    const bool passed = std::abs(on.hdr - 5.f) < .02f && on.halo > .005f && off.halo < .005f && off.core > .8f
                        && hidden.halo < .005f && hidden.core < .005f && std::abs(thin - .25f) < .02f
                        && std::abs(ui - .4f) < .02f && uiHalo < .005f && error == GL_NO_ERROR;
    post = saved;
    std::cout << "Bloom check " << (passed ? "PASS" : "FAILED") << ": HDR=" << on.hdr << ", halo ON/OFF=" << on.halo
              << "/" << off.halo << ", covered=" << hidden.halo << ", thin=" << thin << ", UI=" << ui
              << ", UI halo=" << uiHalo << ", GL error=" << error << "\n";
    return passed;
}

bool Renderer::CheckMeshes()
{
    if (!IsInitialized() || !postReady)
    {
        std::cerr << "Mesh check FAILED: renderer/HDR sample target unavailable.\n";
        return false;
    }
    const auto cached = meshes;
    const PostSettings saved = post;
    const int savedViewport[] = {viewportX, viewportY, viewportW, viewportH};
    post = PostSettings{};
    const auto pixel = [this](int x, int y, float r, float g, float b)
    {
        float rgba[4] = {};
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glReadPixels(x * sceneW / 1280, sceneH - 1 - y * sceneH / 720, 1, 1, GL_RGBA, GL_FLOAT, rgba);
        return std::abs(rgba[0] - r) < .02f && std::abs(rgba[1] - g) < .02f && std::abs(rgba[2] - b) < .02f;
    };
    Begin({0, 0, 0, 1});
    Rect(20, 20, 40, 40, {1, 0, 0, 1});
    Rect(80, 20, 40, 40, {0, 1, 0, 1});
    Quad({160, 20}, {200, 20}, {210, 60}, {150, 60}, {0, 0, 1, 1});
    Ellipse(50, 130, 30, 20, {0, 0, 1, 1});
    Rect(42, 122, 16, 16, {1, 0, 0, .5f});
    Line({140, 120}, {200, 120}, 8, {0, 1, 0, 1});
    Rect(400, 20, 40, 40, {0, 0, 1, 1, 4});
    Flush();
    const bool geometry = stats.worldCalls == 1 && pixel(30, 30, 1, 0, 0) && pixel(90, 30, 0, 1, 0)
                          && pixel(205, 55, 0, 0, 1) && pixel(208, 25, 0, 0, 0) && pixel(50, 130, .5f, 0, .5f)
                          && pixel(76, 130, 0, 0, 1) && pixel(79, 149, 0, 0, 0) && pixel(170, 120, 0, 1, 0)
                          && pixel(170, 110, 0, 0, 0) && pixel(410, 30, 0, 0, 5);

    // Synthetic two-color texture tests sprite UVs and the font-mask path without loading user assets.
    GLuint texture = 0;
    const unsigned char texels[] = {255, 0, 0, 255, 0, 0, 255, 255};
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, 2, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    Image({texture, 2, 1}, 240, 20, 40, 40);
    Image({texture, 2, 1}, 290, 20, 40, 40, {1, 1, 1, 1}, true);
    Flush();
    const bool textureBatch = stats.worldCalls == 2 && stats.maxBatch >= 2;
    DrawTexture(texture, 1, 340, 20, 40, 40, {0, 1, 0, 1}, false, 0);
    SetOrigin({500, 100});
    Rect(0, 0, 20, 20, {0, 1, 0, 1});
    Image({texture, 2, 1}, 30, 0, 40, 20);
    SetOrigin({0, 0});
    Flush();
    const bool textures = pixel(245, 30, 1, 0, 0) && pixel(275, 30, 0, 0, 1) && pixel(295, 30, 0, 0, 1)
                          && pixel(325, 30, 1, 0, 0) && pixel(345, 30, 0, 1, 0) && pixel(375, 30, 0, 0, 0)
                          && pixel(505, 105, 0, 1, 0) && pixel(535, 105, 1, 0, 0) && pixel(565, 105, 0, 0, 1);
    glDeleteTextures(1, &texture);
    EndScene();

    Resize(1920, 1080);
    glBindTexture(GL_TEXTURE_2D, sceneTexture);
    GLint targetWidth = 0, targetHeight = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &targetWidth);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &targetHeight);
    Begin({0, 0, 0, 1});
    EndScene();
    Text(20, 20, L"Fullscreen text / 전체화면", {1, 1, 1, 1}, 18, 300);
    Flush();
    const auto label = textCache.find(std::make_tuple(18, 300, std::wstring(L"Fullscreen text / 전체화면")));
    bool resolution = targetWidth == 1920 && targetHeight == 1080 && textScale == 3 && label != textCache.end()
                      && label->second.texture && label->second.height >= 54;
    Resize(960, 540);
    resolution = resolution && textCache.empty() && textScale == 2;
    Begin({0, 0, 0, 1});
    // Crossing the batch limit must not replace static mesh buffers or lose instance order.
    for (int i = 0; i < 4100; ++i)
    {
        Rect(20, 20, 10, 10, {0, 1, 0, 1});
    }
    Ellipse(50, 130, 30, 20, {1, 0, 0, 1});
    Flush();
    bool reused = stats.worldCalls == 2 && stats.capacityBreaks == 1 && stats.meshCreates == 0 && pixel(25, 25, 0, 1, 0)
                  && pixel(50, 130, 1, 0, 0);
    for (size_t i = 0; i < meshes.size(); ++i)
    {
        const auto& mesh = meshes[i];
        glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
        GLint bytes = 0, usage = 0;
        glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
        glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_USAGE, &usage);
        reused = reused && mesh.vao == cached[i].vao && mesh.vbo == cached[i].vbo && mesh.count == cached[i].count
                 && bytes == mesh.count * sizeof(Point) && usage == GL_STATIC_DRAW;
    }
    EndScene();
    // Verify actual submissions, reset, batching and phase split without HDR.
    post.enabled = false;
    Begin({0, 0, 0, 1});
    Rect(0, 0, 10, 10, {1, 1, 1, 1});
    EndScene();
    Rect(0, 0, 10, 10, {1, 1, 1, 1});
    Flush();
    bool counters = stats.worldCalls == 1 && stats.uiCalls == 1 && stats.postCalls == 0 && stats.DrawCalls() == 2
                    && stats.instances == 3 && stats.triangles == 6 && stats.uploadBytes == 3 * sizeof(Instance);
    post.enabled = true;
    post.bloom = true;
    post.edgeBlur = true;
    Begin({0, 0, 0, 1});
    EndScene();
    counters = counters && stats.worldCalls == 1 && stats.uiCalls == 0 && stats.postCalls == (postReady ? 11u : 0u)
               && stats.instances == 1;
    // Compare complete HDR images, including overlapping translucent shapes, across batching modes.
    std::vector<float> batchedPixels(static_cast<size_t>(sceneW) * sceneH * 4), immediatePixels(batchedPixels.size());
    const auto renderComparison = [&](bool enabled, std::vector<float>& pixels)
    {
        batching = enabled;
        Begin({0, 0, 0, 1});
        for (int i = 0; i < 100; ++i)
        {
            Rect(200.f + i, 200, 40, 40, {1, 0, 0, .35f});
            Ellipse(220.f + i, 225, 30, 20, {0, 0, 1, .4f, 2});
        }
        Flush();
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glReadPixels(0, 0, sceneW, sceneH, GL_RGBA, GL_FLOAT, pixels.data());
        const auto calls = stats.worldCalls;
        EndScene();
        return calls;
    };
    const auto batchedCalls = renderComparison(true, batchedPixels);
    const auto immediateCalls = renderComparison(false, immediatePixels);
    batching = true;
    const bool batchOrder = batchedCalls == 1 && immediateCalls == 201 && batchedPixels == immediatePixels;
    const GLenum error = glGetError();
    post = saved;
    Resize(savedViewport[2], savedViewport[3]);
    viewportX = savedViewport[0];
    viewportY = savedViewport[1];
    viewportW = savedViewport[2];
    viewportH = savedViewport[3];
    glViewport(viewportX, viewportY, viewportW, viewportH);
    const bool passed =
        resolution && geometry && textures && textureBatch && reused && counters && batchOrder && error == GL_NO_ERROR;
    std::cout << "Mesh check " << (passed ? "PASS" : "FAILED") << ": geometry/order/emission=" << geometry
              << ", texture/flip/mask=" << textures << ", cache/batch/resize=" << reused
              << ", render counters=" << counters << ", texture batch=" << textureBatch
              << ", batching/order equivalence=" << batchOrder << ", native resolution/text=" << resolution
              << ", GL error=" << error << "\n";
    return passed;
}

const Sprite& Renderer::LoadSprite(const std::filesystem::path& file, bool trim, const std::vector<unsigned char>* encoded)
{
    const auto key = std::make_pair(file, trim);
    const auto found = sprites.find(key);
    if (found != sprites.end())
    {
        return found->second;
    }
    Sprite result;
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE)
    {
        std::wcerr << L"Cannot initialize WIC for " << file.wstring() << L"\n";
        return sprites.emplace(key, result).first->second;
    }
    {
        using Microsoft::WRL::ComPtr;
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        ComPtr<IWICStream> memory;
        HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
        if (SUCCEEDED(hr))
        {
            if (encoded)
            {
                hr = encoded->empty() || encoded->size() > 32 * 1024 * 1024 ? E_INVALIDARG : factory->CreateStream(&memory);
                if (SUCCEEDED(hr)) hr = memory->InitializeFromMemory(const_cast<BYTE*>(encoded->data()), static_cast<DWORD>(encoded->size()));
                if (SUCCEEDED(hr)) hr = factory->CreateDecoderFromStream(memory.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder);
            }
            else
            {
                hr = factory->CreateDecoderFromFilename(
                    file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
            }
        }
        if (SUCCEEDED(hr))
        {
            hr = decoder->GetFrame(0, &frame);
        }
        if (SUCCEEDED(hr))
        {
            hr = factory->CreateFormatConverter(&converter);
        }
        if (SUCCEEDED(hr))
        {
            hr = converter->Initialize(frame.Get(),
                GUID_WICPixelFormat32bppRGBA,
                WICBitmapDitherTypeNone,
                nullptr,
                0,
                WICBitmapPaletteTypeCustom);
        }
        UINT w = 0, h = 0;
        if (SUCCEEDED(hr))
        {
            hr = converter->GetSize(&w, &h);
        }
        GLint maxSize = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        if (SUCCEEDED(hr) && w > 0 && h > 0 && w <= 8192 && h <= 8192 && w <= static_cast<UINT>(maxSize)
            && h <= static_cast<UINT>(maxSize))
        {
            std::vector<unsigned char> rgba(static_cast<size_t>(w) * h * 4);
            hr = converter->CopyPixels(nullptr, w * 4, static_cast<UINT>(rgba.size()), rgba.data());
            if (SUCCEEDED(hr))
            {
                const auto region = FindTextureRegion(rgba, w, h, trim);
                const UINT left = region.left, top = region.top, right = region.right, bottom = region.bottom;
                if (right > left && bottom > top)
                {
                    const UINT croppedW = right - left, croppedH = bottom - top;
                    std::vector<unsigned char> pixels(static_cast<size_t>(croppedW) * croppedH * 4);
                    for (UINT row = 0; row < croppedH; ++row)
                    {
                        std::copy_n(rgba.data() + (static_cast<size_t>(row + top) * w + left) * 4,
                            croppedW * 4,
                            pixels.data() + static_cast<size_t>(row) * croppedW * 4);
                    }
                    glGenTextures(1, &result.texture);
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, result.texture);
                    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                    glTexImage2D(GL_TEXTURE_2D,
                        0,
                        GL_SRGB8_ALPHA8,
                        croppedW,
                        croppedH,
                        0,
                        GL_RGBA,
                        GL_UNSIGNED_BYTE,
                        pixels.data());
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                    glGenerateMipmap(GL_TEXTURE_2D);
                    GLint uploadedWidth = 0;
                    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &uploadedWidth);
                    if (uploadedWidth == static_cast<GLint>(croppedW))
                    {
                        result.width = croppedW;
                        result.height = croppedH;
                    }
                    else
                    {
                        glDeleteTextures(1, &result.texture);
                        result = {};
                    }
                }
            }
        }
        if (!result.texture)
        {
            std::wcerr << L"Image unavailable: " << file.wstring() << L" (HRESULT " << hr << L")\n";
        }
    }
    if (SUCCEEDED(initialized))
    {
        CoUninitialize();
    }
    return sprites.emplace(key, result).first->second;
}

void Renderer::Image(const Sprite& sprite, float x, float y, float w, float h, Color tint, bool flip, float emission,
    SpriteFinish finish)
{
    if (!sprite.texture || w <= 0 || h <= 0)
    {
        return;
    }
    DrawTexture(sprite.texture, finish == SpriteFinish::Letterpress ? 3 : 2, x, y, w, h, tint, flip, emission);
}

void Renderer::ImageQuad(const Sprite& sprite, Point a, Point b, Point c, Point d, Color tint)
{
    if (!sprite.texture)
    {
        return;
    }
    PrepareBatch(2, sprite.texture, 0);
    for (Point* point : {&a, &b, &c, &d})
    {
        point->x += drawOrigin.x;
        point->y += drawOrigin.y;
    }
    instances.push_back({a, b, c, d, tint, 0});
    if (!batching)
    {
        ++stats.immediateFlushes;
        DrawInstances();
    }
}

void Renderer::Resize(int width, int height)
{
    width = (std::max)(1, width);
    height = (std::max)(1, height);
    const float scale = (std::min)(width / 1280.f, height / 720.f);
    viewportW = (std::max)(1, static_cast<int>(1280 * scale));
    viewportH = (std::max)(1, static_cast<int>(720 * scale));
    const int rasterScale = std::clamp(static_cast<int>(std::ceil(scale * 2)), 2, 6);
    if (textScale != rasterScale)
    {
        Flush();
        for (const auto& entry : textCache)
        {
            glDeleteTextures(1, &entry.second.texture);
        }
        textCache.clear();
        textScale = rasterScale;
    }
    ResizeTargets(viewportW, viewportH);
    viewportX = (width - viewportW) / 2;
    viewportY = (height - viewportH) / 2;
}

void Renderer::Begin(Color background, bool renderWorld)
{
    worldActive = false;
    stats = {};
    if (pendingGpuFrame)
    {
        GLint available = 0;
        glGetQueryObjectiv(timestamps[4], GL_QUERY_RESULT_AVAILABLE, &available);
        if (available)
        {
            GLuint64 times[5];
            for (int i = 0; i < 5; ++i) glGetQueryObjectui64v(timestamps[i], GL_QUERY_RESULT, &times[i]);
            stats.gpuSampleFrame = pendingGpuFrame;
            stats.gpuShadowMs = (times[1]-times[0]) / 1.e6;
            stats.gpuWorldMs = (times[2]-times[1]) / 1.e6;
            stats.gpuPostMs = (times[4]-times[3]) / 1.e6;
            pendingGpuFrame = 0;
        }
    }
    samplingGpu = renderWorld && profileFrame && profileFrame % 30 == 0 && !pendingGpuFrame && world && world->Ready();
    if (samplingGpu && !timestamps[0]) glGenQueries(5, timestamps);
    uiPass = !renderWorld;
    drawOrigin = {0, 0};
    instances.clear();
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_FRAMEBUFFER_SRGB); // The presentation shader performs the single output encoding.
    glBindFramebuffer(GL_FRAMEBUFFER, outputFramebuffer);
    glClearColor(.008f, .012f, .022f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    scenePass = renderWorld && postReady && post.enabled;
    if (scenePass)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
        glViewport(0, 0, sceneW, sceneH);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    else
    {
        glViewport(viewportX, viewportY, viewportW, viewportH);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    Rect(0, 0, 1280, 720, background);
}

void Renderer::Flush()
{
    if (!instances.empty())
    {
        ++stats.explicitFlushes;
    }
    DrawInstances();
}

void Renderer::DrawInstances()
{
    if (instances.empty())
    {
        return;
    }
    const auto& mesh = meshes[0];
    glUseProgram(program);
    glUniform1i(textured, batchMode);
    glUniform1i(sceneUniform, scenePass ? 1 : 0);
    glUniform1f(emissionUniform, batchEmission);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo);
    glBufferData(GL_ARRAY_BUFFER, instances.size() * sizeof(Instance), instances.data(), GL_STREAM_DRAW);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, batchTexture);
    glDrawArraysInstanced(GL_TRIANGLES, 0, mesh.count, static_cast<GLsizei>(instances.size()));
    ++(uiPass ? stats.uiCalls : stats.worldCalls);
    stats.instances += instances.size();
    stats.triangles += static_cast<size_t>(mesh.count / 3) * instances.size();
    stats.uploadBytes += instances.size() * sizeof(Instance);
    stats.maxBatch = (std::max)(stats.maxBatch, instances.size());
    instances.clear();
}

void Renderer::PrepareBatch(int mode, GLuint texture, float emission)
{
    if (!instances.empty() && (batchMode != mode || batchTexture != texture || batchEmission != emission))
    {
        ++stats.materialBreaks;
        DrawInstances();
    }
    if (instances.size() >= 4096)
    {
        ++stats.capacityBreaks;
        DrawInstances();
    }
    batchMode = mode;
    batchTexture = texture;
    batchEmission = emission;
}

void Renderer::QueueMesh(MeshKind kind, Point a, Point b, Point c, Point d, Color color)
{
    for (Point* point : {&a, &b, &c, &d})
    {
        point->x += drawOrigin.x;
        point->y += drawOrigin.y;
    }
    // Keep submission order; both shape kinds use the same persistent quad.
    PrepareBatch(0, 0, 0);
    instances.push_back({a, b, c, d, color, 0, kind == MeshKind::Ellipse ? 1.f : 0.f});
    if (!batching)
    {
        ++stats.immediateFlushes;
        DrawInstances();
    }
}

void Renderer::Quad(Point a, Point b, Point c, Point d, Color color)
{
    QueueMesh(MeshKind::Quad, a, b, c, d, color);
}

void Renderer::Rect(float x, float y, float w, float h, Color color)
{
    if (w > 0 && h > 0)
    {
        Quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, color);
    }
}

void Renderer::Line(Point a, Point b, float width, Color color)
{
    const float dx = b.x - a.x, dy = b.y - a.y, length = std::sqrt(dx * dx + dy * dy);
    if (length < .001f)
    {
        return;
    }
    const float nx = -dy * width / (2 * length), ny = dx * width / (2 * length);
    Quad({a.x + nx, a.y + ny}, {b.x + nx, b.y + ny}, {b.x - nx, b.y - ny}, {a.x - nx, a.y - ny}, color);
}

void Renderer::Ellipse(float x, float y, float rx, float ry, Color color)
{
    QueueMesh(MeshKind::Ellipse, {x - rx, y - ry}, {x + rx, y - ry}, {x + rx, y + ry}, {x - rx, y + ry}, color);
}

Renderer::TextImage Renderer::MakeText(const std::wstring& text, int size, int maxWidth)
{
    // Native Windows font rasterization supports Korean without an added dependency.
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc)
    {
        return {};
    }
    HFONT font = CreateFontW(-size,
        0,
        0,
        0,
        FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_TT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY,
        DEFAULT_PITCH,
        L"Malgun Gothic");
    if (!font)
    {
        DeleteDC(dc);
        return {};
    }
    HGDIOBJ oldFont = SelectObject(dc, font);
    RECT bounds = {0, 0, maxWidth, 0};
    const UINT format = DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX;
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &bounds, format | DT_CALCRECT);
    const int width = (std::max)(1L, bounds.right), height = (std::max)(1L, bounds.bottom);
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    TextImage result = {};
    if (bitmap && pixels)
    {
        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        PatBlt(dc, 0, 0, width, height, BLACKNESS);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        RECT target = {0, 0, width, height};
        DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &target, format);
        GdiFlush();
        std::vector<unsigned char> alpha(static_cast<size_t>(width) * height);
        const auto* rgba = static_cast<const unsigned char*>(pixels);
        for (size_t i = 0; i < alpha.size(); ++i)
        {
            alpha[i] = (std::max)(rgba[i * 4], (std::max)(rgba[i * 4 + 1], rgba[i * 4 + 2]));
        }
        glGenTextures(1, &result.texture);
        glBindTexture(GL_TEXTURE_2D, result.texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, alpha.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        result.width = width;
        result.height = height;
        SelectObject(dc, oldBitmap);
    }
    if (bitmap)
    {
        DeleteObject(bitmap);
    }
    SelectObject(dc, oldFont);
    DeleteObject(font);
    DeleteDC(dc);
    return result;
}

void Renderer::Text(float x, float y, const std::wstring& text, Color color, int size, int maxWidth)
{
    if (text.empty())
    {
        return;
    }
    auto key = std::make_tuple(size, maxWidth, text);
    auto found = textCache.find(key);
    if (found == textCache.end())
    {
        ++stats.textMisses;
        // ponytail: bounded whole-label cache; use a glyph atlas for production dialogue volume.
        if (textCache.size() >= 384)
        {
            Flush(); // Pending instances may still reference a texture being evicted.
            stats.textEvictions += textCache.size();
            for (const auto& entry : textCache)
            {
                glDeleteTextures(1, &entry.second.texture);
            }
            textCache.clear();
        }
        found = textCache.emplace(key, MakeText(text, size * textScale, maxWidth * textScale)).first;
    }
    else
    {
        ++stats.textHits;
    }
    const TextImage& label = found->second;
    if (!label.texture)
    {
        return;
    }
    DrawTexture(label.texture,
        1,
        x,
        y,
        static_cast<float>(label.width) / textScale,
        static_cast<float>(label.height) / textScale,
        color,
        false,
        0);
}

void Renderer::DrawTexture(
    GLuint texture, int mode, float x, float y, float w, float h, Color color, bool flip, float emission)
{
    PrepareBatch(mode, texture, emission);
    x += drawOrigin.x;
    y += drawOrigin.y;
    instances.push_back({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, color, flip ? 1.f : 0.f});
    if (!batching)
    {
        ++stats.immediateFlushes;
        DrawInstances();
    }
}

void Renderer::SetOrigin(Point origin)
{
    // Queued instances already contain their translated corners.
    drawOrigin = origin;
}
