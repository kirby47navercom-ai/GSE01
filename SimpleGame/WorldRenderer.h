#pragma once
#include "Renderer.h"
#include "World3DGeometry.h"
#include "ModelCatalog.h"

class WorldRenderer
{
public:
    WorldRenderer(const std::filesystem::path& directory, Renderer& owner);
    ~WorldRenderer();
    bool Ready() const;

    size_t MeshCount() const
    {
        size_t count = 4 + characters[0].size() + characters[1].size() + characters[2].size();
        for (const auto& asset : modelAssets) count += asset.second.parts.size();
        return count;
    }

    void Begin(float cameraX, float cameraZ, float clock, bool dream);
    void Shape(
        World3D::Primitive kind, World3D::V3 center, World3D::V3 size, Color color, float yaw = 0, float pitch = 0);
    void Beam(World3D::V3 a, World3D::V3 b, float width, Color color);
    void ProjectRing(float x, float z, float radius, float width, Color color, float progress);
    void Human(float x,
        float z,
        float height,
        float facingX,
        float facingZ,
        float phase,
        Color coat,
        bool female,
        CharacterClip clip,
        int appearanceId);
    void Building(float x, float z, float width, float depth, float height, Color color, const std::string& asset, float yaw);
    bool ModelAsset(const std::string& asset, World3D::V3 position, World3D::V3 scale, float yaw,
        const std::string& clip, float seconds, Color tint, float travelled);
    bool CharacterAsset(int appearanceId, World3D::V3 position, float height, float yaw,
        const std::string& clip, float seconds, Color tint);
    void Draw(RenderStats& stats, bool batching, bool hdr, bool performanceMode, const GLuint* timestamps);
    Point Project(float x, float z, float height) const;

private:
    struct Uniforms
    {
        GLint Surface = -1;
        GLint FlipUV = -1;
        GLint AlphaCutoff = -1;
        GLint Skinned = -1;
        GLint Poses = -1;
        GLint Textured = -1;
        GLint BaseColor = -1;
        GLint Light = -1;
        GLint ViewProjection = -1;
        GLint ShadowsEnabled = -1;
        GLint HDR = -1;
        GLint Dream = -1;
        GLint Clock = -1;
        GLint PostalLamps = -1;
        GLint Detail = -1;
        GLint Environment = -1;
        GLint HasEnvironment = -1;
        GLint Shadow = -1;
    } lit, depth;

    struct Mesh
    {
        GLuint vao = 0, vbo = 0, texture = 0, skinVbo = 0, indexBuffer = 0;
        GLsizei count = 0;
        float roughness = .75f, metallic = 0;
        GLuint detail = 0;
    };

    struct Item
    {
        World3D::M4 model;
        Color color;
        std::array<float, 4> animation{};
    };

    struct AssetPart
    {
        Mesh mesh;
        std::string name;
        Assets::Material material;
        std::array<std::vector<Item>, 2> items;
    };

    struct LoadedAsset
    {
        struct Binding
        {
            std::string name;
            World3D::M4 inverseBind, worldBind;
        };
        std::vector<AssetPart> parts;
        Assets::PoseAtlas poses;
        std::map<std::string, float> speeds;
        World3D::V3 low{}, high{};
        GLuint poseTexture = 0;
        bool ownsPoseTexture = true;
        bool usesPose = true;
        std::vector<Binding> bindings;
    };

    Assets::Catalog assetCatalog;
    std::map<std::string, LoadedAsset> modelAssets;
    bool modularCharactersReady = false;
    bool CanAssemble(const Assets::Appearance& appearance) const;
    void LoadModelAssets(const std::filesystem::path& directory, Renderer& owner);
    using ImageCache = std::map<std::vector<unsigned char>, GLuint>;
    bool LoadModelAsset(const Assets::AssetFile& source, Renderer& owner, ImageCache& images,
        const LoadedAsset* sharedRig = nullptr);
    bool QueueAppearance(const Assets::Appearance& appearance, float x, float z, float height,
        float facingX, float facingZ, float phase, Color tint, CharacterClip clip);
    bool QueueAppearanceClip(const Assets::Appearance& appearance, const World3D::M4& transform,
        const std::string& clip, float seconds, Color tint);
    void QueueAssetPart(AssetPart& part, const World3D::M4& model, const std::array<float, 4>& frames,
        Color tint, const Assets::Appearance* appearance = nullptr);
    void DrawModelAssets(RenderStats& stats, bool batching, bool transparent, bool shadow);
    void ReleaseModelAsset(LoadedAsset& asset);

    std::array<Mesh, 4> meshes{};
    std::array<std::vector<Mesh>, 3> characters;
    std::array<World3D::V3, 3> modelSize{};
    std::array<std::vector<Item>, 6> people;
    bool charactersReady = false;
    std::array<GLuint, 2> poseTextures{};
    std::map<std::string, GLuint> detailMaps;
    GLint detailEnabled = -1;
    GLuint streetReflection = 0;
    void BindDetail(GLuint texture);
    void LoadCharacters(const std::filesystem::path& directory, Renderer& owner);
    void DrawPeople(RenderStats& stats, bool batching, bool transparent, bool shadow);
    std::array<std::vector<Item>, 8> batches;
    GLuint program = 0, shadowProgram = 0, instances = 0, shadowFbo = 0, shadowTexture = 0;
    float cameraX = 0, cameraZ = 0;
    float worldClock = 0;
    bool dreamWorld = false;
    World3D::M4 view = World3D::Camera();
    World3D::M4 light = World3D::Ortho(1800, 1, 4500) * World3D::LookAt({-1000, 1900, 800}, {0, 0, 0});
    void Add(World3D::Primitive kind, const World3D::M4& model, Color color);
    void DrawBatch(const Mesh& mesh, const std::vector<Item>& data, RenderStats& stats, bool batching);
};
