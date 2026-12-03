#include "stdafx.h"
#include "GltfAsset.h"
#include "ModelCatalog.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <windows.h>

namespace Assets
{
    int RunModelAssetTests(const std::filesystem::path& directory)
    {
        const auto require = [](bool condition, const char* text)
        {
            if (!condition)
            {
                throw std::runtime_error(text);
            }
        };
        const auto close = [](float a, float b)
        {
            return std::abs(a - b) < .001f;
        };
        const auto corrupt = std::filesystem::temp_directory_path()
                             / (L"project13-glb-invalid-" + std::to_wstring(GetCurrentProcessId()) + L".glb");
        try
        {
            Model fixture;
            fixture.nodes.resize(2);
            fixture.nodes[1].parent = 0;
            fixture.nodes[1].translation = {0, 1, 0, 0};
            fixture.nodeOrder = {0, 1};
            fixture.joints.push_back({1, World3D::Model({0, -1, 0}, {1, 1, 1})});
            Track translation;
            translation.node = 0;
            translation.times = {0, 1};
            translation.values = {{0, 0, 0, 0}, {2, 0, 0, 0}};
            Track rotation;
            rotation.node = 1;
            rotation.path = TrackPath::Rotation;
            rotation.times = {0, 1};
            rotation.values = {{0, 0, 0, 1}, {0, 1, 0, 0}};
            fixture.clips.push_back({"turn", 0, 1, false, {translation, rotation}});
            std::vector<M4> world;
            require(SampleNodes(fixture, 0, .5f, world) && close(world[1].v[12], 1) && close(world[1].v[13], 1)
                        && close(world[1].v[0], 0) && close(world[1].v[2], -1),
                "hierarchy, translation and quaternion halfway sample");
            const auto joint = world[1] * fixture.joints[0].inverseBind;
            require(close(joint.v[12], 1) && close(joint.v[13], 0),
                "inverse bind is applied after animated world transform");
            fixture.clips[0].tracks[0].interpolation = Interpolation::Step;
            require(SampleNodes(fixture, 0, .9f, world) && close(world[0].v[12], 0), "STEP holds preceding key");
            fixture.clips[0].tracks[0].interpolation = Interpolation::CubicSpline;
            fixture.clips[0].tracks[0].values = {
                {0, 0, 0, 0}, {0, 0, 0, 0}, {2, 0, 0, 0}, {0, 0, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}};
            require(SampleNodes(fixture, 0, .5f, world) && close(world[0].v[12], .75f), "CUBICSPLINE tangent and span");
            fixture.clips[0].tracks[1].values[1] = {0, 0, 0, -1};
            require(SampleNodes(fixture, 0, .5f, world) && close(world[1].v[0], 1), "quaternion shortest path");
            std::string error;
            const auto parsed = [&](bool condition)
            {
                if (!condition)
                {
                    throw std::runtime_error(error);
                }
            };
            PoseAtlas atlas;
            require(BakePoses(fixture, 30, atlas, error) && atlas.bones == 1 && atlas.frames == 32,
                "named animation bake includes bind row and dynamic frame count");
            require(Frames(atlas, "turn", 99)[0] == 31 && Frames(atlas, "missing", .1f)[0] == 0,
                "one-shot clamps to end; missing clip selects bind pose");
            fixture.clips[0].loop = true;
            require(BakePoses(fixture, 30, atlas, error)
                        && close(Frames(atlas, "turn", .25f)[0], Frames(atlas, "turn", 1.25f)[0]),
                "loop wraps by duration");

            Catalog catalog;
            parsed(LoadModelCatalog(directory, catalog, error));
            require(catalog.residents.size() >= 350 && catalog.files.count("npc"),
                "350 stable NPC identities and common rig");
            for (const auto* id : {"street-crossing","postal-kiosk","pickup-soul","pickup-weapon","pickup-heal","pickup-magnet"})
                require(catalog.files.count(id) == 1, "world fixtures and drops are shipped in the catalog");
            require(
                catalog.partAssets.at(catalog.residents.at(1).parts[0]) == "npc", "modular parts share one NPC asset");
            require(catalog.residents.at(1).colors.count("mat-skin") && !catalog.orphe.parts[0].empty()
                        && !catalog.echo.parts[0].empty(),
                "palette overrides and special NPC templates");
            size_t files = 0;
            for (const auto& entry : catalog.files)
            {
                Model model;
                parsed(LoadGlb(entry.second.file, model, error));
                require(!model.parts.empty() && model.high.y > model.low.y, "asset bind bounds in original metres");
                for (const auto& part : model.parts)
                    require(part.indices.size() % 3 == 0 && std::all_of(part.indices.begin(), part.indices.end(),
                        [&](unsigned int i) { return i < part.vertices.size(); }), "valid uploaded triangle indices");
                if (!model.clips.empty())
                {
                    parsed(BakePoses(model, entry.second.fps, atlas, error));
                    for (const auto& clip : model.clips)
                    {
                        require(SampleNodes(
                                    model, static_cast<int>(&clip - model.clips.data()), clip.duration * .4f, world),
                            "all actual exported clips sample without non-finite transforms");
                    }
                }
                if (entry.first == "npc")
                {
                    require(std::any_of(model.nodes.begin(),
                                model.nodes.end(),
                                [](const Node& n)
                                {
                                    return n.name == "socket-hand.R";
                                }),
                        "hand socket is retained as a named node");
                    for (const auto& appearance : catalog.residents)
                    {
                        for (const auto& name : appearance.second.parts)
                        {
                            if (!name.empty())
                            {
                                require(
                                    std::any_of(model.parts.begin(),
                                        model.parts.end(),
                                        [&](const Part& p)
                                        {
                                            return p.name == name;
                                        })
                                        || (catalog.partFallbacks.count(name)
                                            && std::filesystem::is_regular_file(catalog.partFallbacks.at(name).file)),
                                    "catalog character part exists in the common bundle or an explicit fallback file");
                            }
                        }
                    }
                    const auto before = model.parts.size();
                    {
                        std::ofstream out(corrupt, std::ios::binary);
                        out << "glTF\0bad";
                    }
                    require(!LoadGlb(corrupt, model, error) && model.parts.size() == before && !error.empty(),
                        "truncated file reports failure without replacing existing model");
                }
                ++files;
            }
            require(files >= 36, "environment, NPC and seven creature files are discoverable");
            std::error_code ignored;
            std::filesystem::remove(corrupt, ignored);
            std::cout << "PASS: GLB loader, catalog, skeleton, curves, poses, failure preservation; files=" << files
                      << ". No GPU or game window was used.\n";
            return 0;
        }
        catch (const std::exception& exception)
        {
            std::error_code ignored;
            std::filesystem::remove(corrupt, ignored);
            std::cerr << "Asset check FAILED: " << exception.what() << '\n';
            return 1;
        }
    }
}
