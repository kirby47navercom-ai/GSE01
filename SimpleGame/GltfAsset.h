#pragma once
#include "World3DMath.h"
#include <filesystem>
#include <string>
#include <vector>

namespace Assets
{
    using World3D::M4;
    using World3D::V3;
    using Float4 = std::array<float, 4>;

    struct Vertex
    {
        V3 position, normal;
        float u = 0, v = 0;
        Float4 joints{}, weights{1, 0, 0, 0};
    };

    struct Material
    {
        std::string name;
        Float4 color{1, 1, 1, 1}; // glTF factors and catalog colors are linear RGB.
        V3 emission{};
        int image = -1;
        float alphaCutoff = 0;
        float roughness = .75f, metallic = 0;
        bool blend = false;
    };

    struct Part
    {
        std::string name;
        int material = 0;
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;
    };

    struct Node
    {
        std::string name;
        int parent = -1;
        Float4 translation{}, rotation{0, 0, 0, 1}, scale{1, 1, 1, 0};
        M4 matrix = M4::Identity();
        bool matrixTransform = false;
    };

    enum class TrackPath
    {
        Translation,
        Rotation,
        Scale
    };
    enum class Interpolation
    {
        Linear,
        Step,
        CubicSpline
    };

    struct Track
    {
        int node = -1;
        TrackPath path = TrackPath::Translation;
        Interpolation interpolation = Interpolation::Linear;
        std::vector<float> times;
        std::vector<Float4> values;
    };

    struct Clip
    {
        std::string name;
        float start = 0, duration = 0;
        bool loop = true;
        std::vector<Track> tracks;
    };

    struct Joint
    {
        int node = -1;
        M4 inverseBind = M4::Identity();
    };

    struct Model
    {
        std::vector<Part> parts;
        std::vector<Material> materials;
        std::vector<std::vector<unsigned char>> images;
        std::vector<Node> nodes;
        std::vector<int> nodeOrder;
        std::vector<Joint> joints;
        std::vector<Clip> clips;
        V3 low{}, high{}; // Bind bounds in metres; modular parts retain their common foot origin.
    };

    struct BakedClip
    {
        std::string name;
        int first = 0, frames = 1;
        float duration = 0;
        bool loop = true;
    };

    struct PoseAtlas
    {
        int bones = 0, frames = 0;
        std::vector<M4> matrices; // Row zero is the bind pose; following rows are named clips.
        std::vector<BakedClip> clips;
    };

    // On failure, output is unchanged and error contains the failing contract.
    bool LoadGlb(const std::filesystem::path& file, Model& output, std::string& error);
    bool SampleNodes(const Model& model, int clip, float seconds, std::vector<M4>& output);
    bool BakePoses(const Model& model, float fps, PoseAtlas& output, std::string& error);
    std::array<float, 4> Frames(const PoseAtlas& atlas, const std::string& clip, float seconds);
    int RunModelAssetTests(const std::filesystem::path& directory);
}
