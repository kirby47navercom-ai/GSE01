#pragma once
#include "Math.h"
#include <algorithm>
#include <array>
#include <cstddef>

namespace WorldPresentation
{
    constexpr float HeroHeight = 56, ResidentHeight = 52, MonsterHeight = 68, BossHeight = 112;

    struct Footprint
    {
        Vec frontLeft, frontRight, backLeft;
    };

    // Normalized landmarks in the alpha-trimmed sprites; rendering maps them to collision corners.
    inline constexpr std::array<Footprint, 2> BuildingFeet{
        {{{.16f, .985f}, {.99f, .985f}, {.025f, .80f}}, {{.17f, .97f}, {.99f, .97f}, {.025f, .79f}}}};

    inline Vec MapBuildingPoint(Vec uv, const Footprint& source, Vec frontLeft, Vec frontRight, Vec backLeft)
    {
        const Vec u = source.frontRight - source.frontLeft;
        const Vec v = source.backLeft - source.frontLeft;
        const Vec delta = uv - source.frontLeft;
        const float determinant = u.x * v.y - u.y * v.x;
        const float alongFront = (delta.x * v.y - delta.y * v.x) / determinant;
        const float alongDepth = (u.x * delta.y - u.y * delta.x) / determinant;
        return frontLeft + (frontRight - frontLeft) * alongFront + (backLeft - frontLeft) * alongDepth;
    }

    struct Rect
    {
        float x, y, w, h;

        bool Overlaps(const Rect& other) const
        {
            return x < other.x + other.w + 6 && x + w + 6 > other.x && y < other.y + other.h + 6 && y + h + 6 > other.y;
        }
    };

    inline bool PlaceLabel(
        Vec anchor, float width, float height, std::array<Rect, 64>& occupied, size_t& count, Rect& result)
    {
        if (count >= occupied.size())
        {
            return false;
        }
        const float x = std::clamp(anchor.x - width * .5f, 16.f, 1264.f - width);
        const float y = std::clamp(anchor.y - height, 16.f, 704.f - height);
        for (int attempt = 0; attempt < 11; ++attempt)
        {
            const int row = (attempt + 1) / 2;
            Rect candidate{x, y + (attempt % 2 ? -1 : 1) * row * (height + 8), width, height};
            if (candidate.y < 16 || candidate.y + height > 704)
            {
                continue;
            }
            bool free = true;
            for (size_t i = 0; i < count; ++i)
            {
                if (candidate.Overlaps(occupied[i]))
                {
                    free = false;
                    break;
                }
            }
            if (free)
            {
                occupied[count++] = candidate;
                result = candidate;
                return true;
            }
        }
        return false; // Prefer hiding a secondary caption over covering another name or the HUD.
    }
}
