#pragma once
#include "GltfAsset.h"
#include <map>

namespace Assets
{
    inline constexpr std::array<const char*, 7> Slots{"body", "hair", "upper", "lower", "feet", "accessory", "weapon"};

    struct Appearance
    {
        std::array<std::string, 7> parts;
        std::map<std::string, Float4> colors;
    };

    struct AssetFile
    {
        std::string id;
        std::filesystem::path file;
        float fps = 30;
        std::map<std::string, bool> loops;
        std::map<std::string, float> speeds;
    };

    struct Catalog
    {
        std::map<std::string, AssetFile> files;
        std::map<std::string, std::string> partAssets;
        std::map<std::string, AssetFile> partFallbacks;
        std::map<int, Appearance> residents;
        Appearance player, orphe, echo;
        float characterHeight = 1.8f;
    };

    // Catalog IDs and NPC IDs are stable; array order is never used as identity.
    bool LoadModelCatalog(const std::filesystem::path& models, Catalog& output, std::string& error);
}
