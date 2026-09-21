#pragma once
#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <tuple>
#include <vector>
#include "Dependencies/glew.h"

struct Point
{
    float x, y;
};

struct Color
{
    float r, g, b, a = 1.f, emission = 0.f;
};

struct PostSettings
{
    bool enabled = true, bloom = true, vignette = true, edgeBlur = true;
    float exposure = 1.3f, bloomStrength = .45f, vignetteStrength = .32f, blurStrength = .65f;
};

struct Sprite
{
    GLuint texture = 0;
    int width = 0, height = 0;
};

struct RenderStats
{
    size_t worldCalls = 0, postCalls = 0, uiCalls = 0;
    size_t instances = 0, triangles = 0, uploadBytes = 0;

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
        return program && instanceVbo && meshes[0].vao && meshes[0].count && meshes[1].vao && meshes[1].count;
    }

    void Resize(int width, int height);
    void Begin(Color background);
    void EndScene();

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
    PostSettings post;
    const Sprite& LoadSprite(const std::filesystem::path& file);
    void Image(const Sprite& sprite,
        float x,
        float y,
        float w,
        float h,
        Color tint = {1, 1, 1, 1},
        bool flip = false,
        float emission = 0);
    void Flush();
    void SetOrigin(Point origin);
    void Rect(float x, float y, float w, float h, Color color);
    void Quad(Point a, Point b, Point c, Point d, Color color);
    void Line(Point a, Point b, float width, Color color);
    void Ellipse(float x, float y, float rx, float ry, Color color);
    void Text(float x, float y, const std::wstring& text, Color color, int size = 18, int maxWidth = 1160);

private:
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
    };

    struct TextImage
    {
        GLuint texture;
        int width, height;
    };

    bool CreateMesh(Mesh& mesh, const Point* points, GLsizei count);
    void QueueMesh(MeshKind kind, Point a, Point b, Point c, Point d, Color color);
    void DrawInstances(int mode = 0, GLuint texture = 0, float emission = 0);
    TextImage MakeText(const std::wstring& text, int size, int maxWidth);
    bool CreateTarget(GLuint& fbo, GLuint& texture, int w, int h);
    void PostPass(GLuint destination, GLuint source, int mode, float dx = 0, float dy = 0);
    void DrawTexture(
        GLuint texture, int mode, float x, float y, float w, float h, Color tint, bool flip, float emission);
    std::array<Mesh, 2> meshes;
    std::vector<Instance> instances;
    MeshKind batchMesh = MeshKind::Quad;
    Point drawOrigin{0, 0};
    std::map<std::tuple<int, int, std::wstring>, TextImage> textCache;
    std::map<std::filesystem::path, Sprite> sprites;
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
};
