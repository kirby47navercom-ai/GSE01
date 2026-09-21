#pragma once
#include <cmath>

struct Vec
{
    float x = 0, y = 0;

    Vec operator+(Vec b) const
    {
        return {x + b.x, y + b.y};
    }

    Vec operator-(Vec b) const
    {
        return {x - b.x, y - b.y};
    }

    Vec operator*(float s) const
    {
        return {x * s, y * s};
    }
};

inline float Length(Vec v)
{
    return std::sqrt(v.x * v.x + v.y * v.y);
}

inline Vec Unit(Vec v)
{
    const float length = Length(v);
    return length > .001f ? v * (1.f / length) : Vec{};
}
