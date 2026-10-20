#include "../SimpleGame/CharacterModel.h"
#include <cassert>
#include <iostream>

int main()
{
    for (const char* sex : {"female", "male", "hotel"})
    {
        const auto directory = std::filesystem::path("SimpleGame/Assets/Models");
        std::vector<ModelPart> parts;
        assert(LoadCharacterModel(directory / (std::string(sex) + ".model"), parts));
        const bool hotel = std::string(sex) == "hotel";
        assert(parts.size() == (hotel ? 5 : 14));
        size_t vertices = 0;
        float low = 2, high = -2, width = 0;
        for (const auto& part : parts)
        {
            assert(part.texture.empty() || std::filesystem::exists(directory / part.texture));
            for (const auto& vertex : part.vertices)
            {
                low = std::min(low, vertex.position.y);
                high = std::max(high, vertex.position.y);
                width = std::max(width, std::abs(vertex.position.x));
            }
            vertices += part.vertices.size();
        }
        assert(low >= -.001f && high > .999f && width < (hotel ? .45f : .75f));
        assert(vertices > (hotel ? 20000 : 50000));
        std::cout << sex << ": parts=" << parts.size() << " triangles=" << vertices / 3 << " width_ratio=" << width * 2
                  << '\n';
        auto old = parts.size();
        assert(!LoadCharacterModel(directory / "missing.model", parts) && parts.size() == old);
    }
    std::cout
        << "PASS: reference meshes, UV textures, normalization, pose width and failed-load preservation. No graphics.\n";
}
