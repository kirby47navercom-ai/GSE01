#include "stdafx.h"
#include "ModelCatalog.h"
#include "Dependencies/AssetLoading/json.hpp"
#include <fstream>
#include <set>
#include <stdexcept>

namespace Assets
{
    namespace
    {
        using Json = nlohmann::json;

        Json ReadJson(const std::filesystem::path& file)
        {
            if (std::filesystem::file_size(file) > 8 * 1024 * 1024)
            {
                throw std::runtime_error("Model manifest exceeds 8 MiB");
            }
            std::ifstream in(file, std::ios::binary);
            if (!in)
            {
                throw std::runtime_error("Cannot open model manifest");
            }
            return Json::parse(in);
        }

        std::filesystem::path SafeFile(const std::filesystem::path& root, const std::string& relative)
        {
            const auto path = std::filesystem::u8path(relative);
            if (path.empty() || path.is_absolute() || path.has_root_name())
            {
                throw std::runtime_error("Invalid model manifest path");
            }
            for (const auto& part : path)
            {
                if (part == "..")
                {
                    throw std::runtime_error("Model manifest path escapes its directory");
                }
            }
            const auto base = std::filesystem::weakly_canonical(root);
            const auto result = std::filesystem::weakly_canonical(root / path);
            auto a = base.begin(), b = result.begin();
            for (; a != base.end() && b != result.end() && *a == *b; ++a, ++b)
            {
            }
            if (a != base.end())
            {
                throw std::runtime_error("Model symlink escapes its directory");
            }
            return result;
        }

        Float4 Color(const Json& value)
        {
            if (!value.is_array() || value.size() != 3)
            {
                throw std::runtime_error("Expected RGB model color");
            }
            Float4 result{value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), 1};
            for (float v : result)
            {
                if (!std::isfinite(v) || v < 0 || v > 1)
                {
                    throw std::runtime_error("Model color must be finite linear RGB");
                }
            }
            return result;
        }

        bool Excluded(const std::filesystem::path& path)
        {
            for (const auto& part : path)
            {
                if (part == "Source" || part == "previews")
                {
                    return true;
                }
            }
            return false;
        }
    }

    bool LoadModelCatalog(const std::filesystem::path& models, Catalog& output, std::string& error)
    {
        try
        {
            Catalog catalog;
            const auto root = models / L"LowPolyModular";
            const auto json = ReadJson(root / L"npc-parts.json");
            if (json.at("schema_version") != 1 || json.at("units") != "metres")
            {
                throw std::runtime_error("Unsupported NPC catalog schema or units");
            }
            catalog.characterHeight = json.at("character_height_m").get<float>();
            if (!std::isfinite(catalog.characterHeight) || catalog.characterHeight <= 0 || catalog.characterHeight > 10)
            {
                throw std::runtime_error("Invalid catalog character height");
            }
            std::map<std::pair<std::string, int>, std::string> partNames;
            std::set<std::string> bundledParts;
            const auto rigRoot = root / L"Rigged";
            const auto rigFile = rigRoot / L"rig-animation-manifest.json";
            if (std::filesystem::exists(rigFile))
            {
                const auto manifest = ReadJson(rigFile);
                if (manifest.at("schema_version") != 1)
                {
                    throw std::runtime_error("Unsupported rig manifest schema");
                }
                for (const auto& entry : manifest.at("assets"))
                {
                    AssetFile asset;
                    asset.id = entry.at("id").get<std::string>();
                    asset.file = SafeFile(rigRoot, entry.at("glb").get<std::string>());
                    asset.fps = manifest.value("fps", 30.f);
                    if (asset.id.empty() || !std::isfinite(asset.fps) || asset.fps < 1 || asset.fps > 120)
                    {
                        throw std::runtime_error("Invalid rig asset ID or FPS");
                    }
                    for (const auto& clip : entry.at("clips"))
                    {
                        const auto name = clip.at("name").get<std::string>();
                        if (!asset.loops.emplace(name, clip.at("loop").get<bool>()).second)
                        {
                            throw std::runtime_error("Duplicate manifest clip name");
                        }
                        const float speed = clip.value("speed", 0.f);
                        if (!std::isfinite(speed) || speed < 0 || speed > 100)
                        {
                            throw std::runtime_error("Invalid clip speed");
                        }
                        asset.speeds[name] = speed;
                    }
                    if (!catalog.files.emplace(asset.id, std::move(asset)).second)
                    {
                        throw std::runtime_error("Duplicate rig asset ID");
                    }
                }
            }
            for (const auto& entry : json.at("catalog"))
            {
                const auto name = entry.at("name").get<std::string>();
                if (name.empty())
                {
                    throw std::runtime_error("Empty catalog asset name");
                }
                const bool character = entry.at("kind") == "character";
                if (character)
                {
                    const auto key = std::make_pair(entry.at("slot").get<std::string>(), entry.at("index").get<int>());
                    if (!partNames.emplace(key, name).second)
                    {
                        throw std::runtime_error("Duplicate character part index");
                    }
                }
                if (character && catalog.files.count("npc"))
                {
                    catalog.partAssets[name] = "npc";
                    bundledParts.insert(name);
                    auto path = SafeFile(root, entry.at("file").get<std::string>());
                    const auto rigged = rigRoot / L"parts" / path.filename();
                    if (std::filesystem::exists(rigged))
                    {
                        path = rigged;
                    }
                    catalog.partFallbacks.emplace(name, AssetFile{name, path});
                }
                else
                {
                    auto path = SafeFile(root, entry.at("file").get<std::string>());
                    const auto rigged = rigRoot / L"parts" / path.filename();
                    if (character && std::filesystem::exists(rigged))
                    {
                        path = rigged;
                    }
                    if (!catalog.files.emplace(name, AssetFile{name, path}).second)
                    {
                        throw std::runtime_error("Duplicate catalog asset name");
                    }
                    catalog.partAssets[name] = name;
                }
            }
            const auto appearance = [&](const Json& entry)
            {
                Appearance result;
                for (size_t i = 0; i < Slots.size(); ++i)
                {
                    const int index = entry.at("parts").at(Slots[i]).get<int>();
                    if (index == -1 && (i == 1 || i >= 5))
                    {
                        continue;
                    }
                    const auto part = partNames.find({Slots[i], index});
                    if (part == partNames.end())
                    {
                        throw std::runtime_error("NPC references an unknown or missing required part");
                    }
                    result.parts[i] = part->second;
                    if (entry.contains("mesh_names") && entry.at("mesh_names").at(Slots[i]) != part->second)
                    {
                        throw std::runtime_error("NPC part index and mesh name disagree");
                    }
                }
                const auto& colors = entry.at("colors");
                const int palette = colors.at("palette").get<int>(), hair = colors.at("hair").get<int>(),
                          skin = colors.at("skin").get<int>();
                const auto& palettes = json.at("palettes");
                if (palette < 0 || palette >= static_cast<int>(palettes.size())
                    || palettes.at(palette).at("index") != palette || hair < 0
                    || hair >= static_cast<int>(json.at("hair_colors").size()) || skin < 0
                    || skin >= static_cast<int>(json.at("skin_colors").size()))
                {
                    throw std::runtime_error("NPC color index is out of range");
                }
                result.colors["mat-cloth"] = Color(palettes.at(palette).at("cloth"));
                result.colors["mat-lining"] = Color(palettes.at(palette).at("lining"));
                result.colors["mat-hair"] = Color(json.at("hair_colors").at(hair));
                result.colors["mat-skin"] = Color(json.at("skin_colors").at(skin));
                return result;
            };
            for (const auto& entry : json.at("npcs"))
            {
                const int id = entry.at("npc_id").get<int>();
                if (id <= 0 || id > 1000000 || !catalog.residents.emplace(id, appearance(entry)).second)
                {
                    throw std::runtime_error("Invalid or duplicate NPC ID");
                }
            }
            if (catalog.residents.empty())
            {
                throw std::runtime_error("NPC catalog is empty");
            }
            catalog.player = catalog.residents.begin()->second;
            catalog.orphe = catalog.player;
            for (const auto& entry : json.at("special_npcs"))
            {
                if (entry.at("npc_id") == "orphe")
                {
                    catalog.orphe = appearance(entry);
                }
            }
            catalog.echo = appearance(json.at("echo_template"));
            std::set<std::filesystem::path> known;
            for (const auto& entry : catalog.files)
            {
                known.insert(std::filesystem::weakly_canonical(entry.second.file));
            }
            for (const auto& entry : std::filesystem::recursive_directory_iterator(models))
            {
                if (!entry.is_regular_file() || entry.path().extension() != L".glb" || Excluded(entry.path()))
                {
                    continue;
                }
                const auto path = std::filesystem::weakly_canonical(entry.path());
                const auto name = entry.path().stem().u8string();
                const std::string id(name.begin(), name.end());
                if (known.count(path) || bundledParts.count(id))
                {
                    continue;
                }
                if (catalog.files.size() >= 2048 || !catalog.files.emplace(id, AssetFile{id, path}).second)
                {
                    throw std::runtime_error("Duplicate GLB filename stem or more than 2048 assets");
                }
                known.insert(path);
            }
            output = std::move(catalog);
            error.clear();
            return true;
        }
        catch (const std::exception& exception)
        {
            error = exception.what();
            return false;
        }
    }
}
