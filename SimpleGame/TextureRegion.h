#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

struct TextureRegion
{
    uint32_t left = 0, top = 0, right = 0, bottom = 0;
};

inline TextureRegion FindTextureRegion(
    const std::vector<unsigned char>& rgba, uint32_t width, uint32_t height, bool trim)
{
    if (!width || !height || static_cast<uint64_t>(width) * height * 4 > rgba.size())
    {
        return {};
    }
    // UV-mapped textures require their original canvas, even when every texel is transparent.
    if (!trim)
    {
        return {0, 0, width, height};
    }
    TextureRegion region{width, height, 0, 0};
    for (uint32_t y = 0; y < height; ++y)
    {
        for (uint32_t x = 0; x < width; ++x)
        {
            if (rgba[(static_cast<size_t>(y) * width + x) * 4 + 3] > 8)
            {
                region.left = std::min(region.left, x);
                region.top = std::min(region.top, y);
                region.right = std::max(region.right, x + 1);
                region.bottom = std::max(region.bottom, y + 1);
            }
        }
    }
    if (region.right <= region.left || region.bottom <= region.top)
    {
        return {};
    }
    if (region.left)
    {
        --region.left;
    }
    if (region.top)
    {
        --region.top;
    }
    region.right = std::min(width, region.right + 1);
    region.bottom = std::min(height, region.bottom + 1);
    return region;
}
