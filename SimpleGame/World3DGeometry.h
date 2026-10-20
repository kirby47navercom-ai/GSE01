#pragma once
#include "World3DMath.h"
#include <vector>

namespace World3D
{
    enum class Primitive
    {
        Box,
        Cylinder,
        Sphere,
        Coat,
        Count
    };

    struct Vertex
    {
        V3 position, normal;
    };

    inline std::vector<Vertex> Generate(Primitive kind)
    {
        std::vector<Vertex> vertices;
        const auto triangle = [&](V3 a, V3 b, V3 c, V3 normal)
        {
            vertices.push_back({a, normal});
            vertices.push_back({b, normal});
            vertices.push_back({c, normal});
        };
        if (kind == Primitive::Box)
        {
            const V3 corners[] = {{-.5f, -.5f, -.5f},
                {.5f, -.5f, -.5f},
                {.5f, .5f, -.5f},
                {-.5f, .5f, -.5f},
                {-.5f, -.5f, .5f},
                {.5f, -.5f, .5f},
                {.5f, .5f, .5f},
                {-.5f, .5f, .5f}};
            const int faces[][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {0, 4, 7, 3}, {5, 1, 2, 6}, {3, 7, 6, 2}, {0, 1, 5, 4}};
            const V3 normals[] = {{0, 0, 1}, {0, 0, -1}, {-1, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
            for (int i = 0; i < 6; ++i)
            {
                triangle(corners[faces[i][0]], corners[faces[i][1]], corners[faces[i][2]], normals[i]);
                triangle(corners[faces[i][0]], corners[faces[i][2]], corners[faces[i][3]], normals[i]);
            }
        }
        else if (kind == Primitive::Sphere)
        {
            const auto point = [](int lat, int lon)
            {
                const float a = lat * 3.14159265f / 12, b = lon * 6.2831853f / 16;
                return V3{.5f * std::sin(a) * std::cos(b), .5f * std::cos(a), .5f * std::sin(a) * std::sin(b)};
            };
            const auto smooth = [&](V3 a, V3 b, V3 c)
            {
                for (V3 p : {a, b, c})
                {
                    vertices.push_back({p, Unit(p)});
                }
            };
            for (int y = 0; y < 12; ++y)
            {
                for (int x = 0; x < 16; ++x)
                {
                    const V3 a = point(y, x), b = point(y + 1, x), c = point(y + 1, x + 1), d = point(y, x + 1);
                    smooth(a, b, c);
                    smooth(a, c, d);
                }
            }
        }
        else
        {
            const float top = kind == Primitive::Coat ? .28f : .5f;
            for (int i = 0; i < 24; ++i)
            {
                const float a = i * 6.2831853f / 24, b = (i + 1) * 6.2831853f / 24;
                const V3 p{.5f * std::cos(a), -.5f, .5f * std::sin(a)}, q{.5f * std::cos(b), -.5f, .5f * std::sin(b)},
                    r{top * std::cos(b), .5f, top * std::sin(b)}, s{top * std::cos(a), .5f, top * std::sin(a)};
                const V3 na = Unit({std::cos(a), .5f - top, std::sin(a)}),
                         nb = Unit({std::cos(b), .5f - top, std::sin(b)});
                vertices.insert(vertices.end(), {{p, na}, {q, nb}, {r, nb}, {p, na}, {r, nb}, {s, na}});
                triangle({0, -.5f, 0}, q, p, {0, -1, 0});
                triangle({0, .5f, 0}, s, r, {0, 1, 0});
            }
        }
        return vertices;
    }
}
