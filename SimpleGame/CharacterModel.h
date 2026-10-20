#pragma once
#include "World3DMath.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

struct ModelVertex
{
    World3D::V3 position, normal;
    float u, v;
};

struct ModelPart
{
    std::string texture;
    std::vector<ModelVertex> vertices;
};

static_assert(sizeof(ModelVertex) == 32, "Runtime model exporter writes eight 32-bit floats per vertex");

inline bool LoadCharacterModel(const std::filesystem::path& file, std::vector<ModelPart>& result)
{
    std::ifstream input(file, std::ios::binary);
    char magic[8]{};
    uint32_t parts = 0;
    if (!input.read(magic, 8) || std::memcmp(magic, "RVMESH1\0", 8) != 0
        || !input.read(reinterpret_cast<char*>(&parts), 4) || parts == 0 || parts > 64)
    {
        return false;
    }
    std::vector<ModelPart> parsed;
    size_t total = 0;
    for (uint32_t i = 0; i < parts; ++i)
    {
        uint32_t length = 0, count = 0;
        if (!input.read(reinterpret_cast<char*>(&length), 4) || length > 128)
        {
            return false;
        }
        ModelPart part;
        part.texture.resize(length);
        if (!input.read(part.texture.data(), length))
        {
            return false;
        }
        if (part.texture.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_.") != std::string::npos
            || part.texture.find("..") != std::string::npos)
        {
            return false;
        }
        if (!input.read(reinterpret_cast<char*>(&count), 4) || count == 0 || count % 3 || count > 1500000)
        {
            return false;
        }
        total += count;
        if (total > 1500000)
        {
            return false;
        }
        part.vertices.resize(count);
        if (!input.read(reinterpret_cast<char*>(part.vertices.data()), count * sizeof(ModelVertex)))
        {
            return false;
        }
        for (const auto& vertex : part.vertices)
        {
            const auto p = vertex.position, n = vertex.normal;
            const float norm = World3D::Dot(n, n);
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) || std::abs(p.x) > 2 || p.y < -.001f
                || p.y > 1.001f || std::abs(p.z) > 2 || !std::isfinite(norm) || norm < .98f || norm > 1.02f
                || !std::isfinite(vertex.u) || !std::isfinite(vertex.v))
            {
                return false;
            }
        }
        parsed.push_back(std::move(part));
    }
    if (input.peek() != std::char_traits<char>::eof())
    {
        return false;
    }
    result = std::move(parsed);
    return true;
}
