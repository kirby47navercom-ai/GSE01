#pragma once
#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include "World3DGeometry.h"
#include "CharacterAnimation.h"
#include <string>
#include <tuple>
#include <vector>
#include "Dependencies/glew.h"

struct Point
{
    float x, y;
};

class WorldRenderer;
GLuint LinkShaders(const std::filesystem::path& directory, const wchar_t* vertex, const wchar_t* fragment);

struct Color
{
    float r, g, b, a = 1.f, emission = 0.f;
};

struct PostSettings
{
    bool enabled = true, bloom = true, vignette = true, edgeBlur = false;
    float exposure = 1.f, bloomStrength = .12f, vignetteStrength = .12f, blurStrength = .2f;
    float hurt = 0.f; // Per-frame damage/low-health edge tint written by the scene, 0..1.
};

struct Sprite
{
    GLuint texture = 0;
    int width = 0, height = 0;
};

enum class SpriteFinish { ColorImage, Letterpress };

struct RenderStats
{
    uint64_t gpuSampleFrame = 0;
    double gpuShadowMs = 0, gpuWorldMs = 0, gpuPostMs = 0;
    size_t worldCalls = 0, postCalls = 0, uiCalls = 0;
    size_t shadowCalls = 0; // Subset of worldCalls, never added twice to the total.
    size_t instances = 0, triangles = 0, uploadBytes = 0;
    size_t materialBreaks = 0, capacityBreaks = 0, explicitFlushes = 0, immediateFlushes = 0;
    size_t maxBatch = 0, textHits = 0, textMisses = 0, textEvictions = 0, meshCreates = 0;

    size_t DrawCalls() const
    {
        return worldCalls + postCalls + uiCalls;
    }
};

// Logical canvas: 1280 x 720, top-left origin, letterboxed on resize.
class Renderer
{
public:
    explicit Renderer(const std::filesystem::path& shaderDirectory);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool IsInitialized() const
    {
        return program && instanceVbo && meshes[0].vao && meshes[0].count;
    }

    void Resize(int width, int height);
    int ViewportWidth() const { return viewportW; }
    void Begin(Color background, bool renderWorld = true);
    void EndScene();
    bool Is3DReady() const;

    bool InWorld3D() const
    {
        return worldActive;
    }

    void BeginWorld3D(float x, float z, float clock, bool dream);
    void EndWorld3D();
    Point Project3D(float x, float z, float height) const;
    void Shape3D(
        World3D::Primitive kind, World3D::V3 center, World3D::V3 size, Color color, float yaw = 0, float pitch = 0);
    void Beam3D(World3D::V3 a, World3D::V3 b, float width, Color color);
    void ProjectRing3D(float x, float z, float radius, float width, Color color, float progress = -1);
    void Human3D(float x,
        float z,
        float height,
        float facingX,
        float facingZ,
        float phase,
        Color color,
        bool female,
        CharacterClip clip = CharacterClip::Idle,
        int appearanceId = 0);
    void Building3D(float x, float z, float width, float depth, float height, Color color,
        const std::string& asset = "env-building-00-reverie-inn", float yaw = 0);
    bool Model3D(const std::string& asset, World3D::V3 position, World3D::V3 scale, float yaw,
        const std::string& clip = "idle", float seconds = 0, Color tint = {1, 1, 1, 1}, float travelled = -1);
    bool Character3D(int appearanceId, World3D::V3 position, float height, float yaw,
        const std::string& clip, float seconds, Color tint = {1, 1, 1, 1});

    const RenderStats& Stats() const
    {
        return stats;
    }

    bool PostReady() const
    {
        return postReady;
    }

    bool CheckBloom();  // Opt-in GPU regression check; not part of the normal game loop.
    bool CheckMeshes(); // Opt-in cached geometry / instance rendering regression check.
    void SetOutputFramebuffer(GLuint framebuffer) { outputFramebuffer = framebuffer; }
    PostSettings post;
    bool batching = true;
    uint64_t profileFrame = 0;
    bool performanceMode = false;
    std::string meshCacheStatus;
    const Sprite& LoadSprite(const std::filesystem::path& file, bool trim = true,
        const std::vector<unsigned char>* encoded = nullptr);
    void Image(const Sprite& sprite,
        float x,
        float y,
        float w,
        float h,
        Color tint = {1, 1, 1, 1},
        bool flip = false,
        float emission = 0, SpriteFinish finish = SpriteFinish::ColorImage);
    void Flush();
    void ImageQuad(const Sprite& sprite, Point a, Point b, Point c, Point d, Color tint);
    void SetOrigin(Point origin);
    void Rect(float x, float y, float w, float h, Color color);
    void Quad(Point a, Point b, Point c, Point d, Color color);
    void Line(Point a, Point b, float width, Color color);
    void Ellipse(float x, float y, float rx, float ry, Color color);
    void Text(float x, float y, const std::wstring& text, Color color, int size = 18, int maxWidth = 1160);

private:
    GLuint outputFramebuffer = 0;
    std::unique_ptr<WorldRenderer> world;
    bool worldActive = false;
    GLuint sceneDepth = 0;
    int depthW = 0, depthH = 0;
    GLuint depthFramebuffer = 0; // Scene target that currently owns the depth attachment.
    enum class MeshKind
    {
        Quad,
        Ellipse
    };

    struct Mesh
    {
        GLuint vao = 0, vbo = 0;
        GLsizei count = 0;
    };

    struct Instance
    {
        Point a, b, c, d;
        Color color;
        float flip = 0;
        float shape = 0;
    };

    struct TextImage
    {
        GLuint texture;
        int width, height;
    };

    bool CreateMesh(Mesh& mesh, const Point* points, GLsizei count);
    void QueueMesh(MeshKind kind, Point a, Point b, Point c, Point d, Color color);
    void DrawInstances();
    void PrepareBatch(int mode, GLuint texture, float emission);
    TextImage MakeText(const std::wstring& text, int size, int maxWidth);
    bool CreateTarget(GLuint& fbo, GLuint& texture, int w, int h);
    void ResizeTargets(int width, int height);
    GLuint timestamps[5]{};
    uint64_t pendingGpuFrame = 0;
    bool samplingGpu = false;
    void PostPass(GLuint destination, GLuint source, int mode, float dx = 0, float dy = 0);
    void DrawTexture(
        GLuint texture, int mode, float x, float y, float w, float h, Color tint, bool flip, float emission);
    std::array<Mesh, 1> meshes;
    std::vector<Instance> instances;
    int batchMode = 0;
    GLuint batchTexture = 0;
    float batchEmission = 0;
    Point drawOrigin{0, 0};
    std::map<std::tuple<int, int, std::wstring>, TextImage> textCache;
    std::map<std::pair<std::filesystem::path, bool>, Sprite> sprites;
    GLuint program = 0, instanceVbo = 0;
    GLint textured = -1;
    GLint sceneUniform = -1, emissionUniform = -1;
    GLuint postProgram = 0, filterProgram = 0, postVao = 0;
    GLuint sceneFbo = 0, sceneTexture = 0, bloomFbo[2] = {}, bloomTexture[2] = {};
    GLuint blurFbo[2] = {}, blurTexture[2] = {};
    bool scenePass = false, postReady = false;
    bool uiPass = false;
    RenderStats stats;
    int viewportX = 0, viewportY = 0, viewportW = 1280, viewportH = 720;
    int sceneW = 1280, sceneH = 720, filterW = 640, filterH = 360;
    int textScale = 2;
};
