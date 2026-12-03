#pragma once
#include <array>
#include <cmath>

namespace World3D
{
    struct V3
    {
        float x = 0, y = 0, z = 0;

        V3 operator+(V3 b) const
        {
            return {x + b.x, y + b.y, z + b.z};
        }

        V3 operator-(V3 b) const
        {
            return {x - b.x, y - b.y, z - b.z};
        }

        V3 operator*(float s) const
        {
            return {x * s, y * s, z * s};
        }
    };

    inline float Dot(V3 a, V3 b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    inline V3 Cross(V3 a, V3 b)
    {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    inline V3 Unit(V3 a)
    {
        const float n = std::sqrt(Dot(a, a));
        return n > 1.e-6f ? a * (1.f / n) : V3{};
    }

    struct M4
    {
        std::array<float, 16> v{};

        static M4 Identity()
        {
            M4 m;
            m.v = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            return m;
        }
    };

    inline M4 operator*(const M4& a, const M4& b)
    {
        M4 out;
        for (int col = 0; col < 4; ++col)
        {
            for (int row = 0; row < 4; ++row)
            {
                for (int k = 0; k < 4; ++k)
                {
                    out.v[col * 4 + row] += a.v[k * 4 + row] * b.v[col * 4 + k];
                }
            }
        }
        return out;
    }

    inline M4 Perspective(float aspect)
    {
        const float f = 1.f / std::tan(.785398163f * .5f), nearPlane = 10, farPlane = 4000;
        M4 m;
        m.v[0] = f / aspect;
        m.v[5] = f;
        m.v[10] = (farPlane + nearPlane) / (nearPlane - farPlane);
        m.v[11] = -1;
        m.v[14] = 2 * farPlane * nearPlane / (nearPlane - farPlane);
        return m;
    }

    inline M4 Ortho(float extent, float nearPlane, float farPlane)
    {
        M4 m = M4::Identity();
        m.v[0] = m.v[5] = 1.f / extent;
        m.v[10] = -2.f / (farPlane - nearPlane);
        m.v[14] = -(farPlane + nearPlane) / (farPlane - nearPlane);
        return m;
    }

    inline M4 LookAt(V3 eye, V3 target)
    {
        const V3 f = Unit(target - eye), side = Unit(Cross(f, {0, 1, 0})), up = Cross(side, f);
        M4 m = M4::Identity();
        m.v = {side.x,
            up.x,
            -f.x,
            0,
            side.y,
            up.y,
            -f.y,
            0,
            side.z,
            up.z,
            -f.z,
            0,
            -Dot(side, eye),
            -Dot(up, eye),
            Dot(f, eye),
            1};
        return m;
    }

    inline M4 Model(V3 center, V3 size, float yaw = 0, float pitch = 0)
    {
        const float c = std::cos(yaw), s = std::sin(yaw), p = std::cos(pitch), q = std::sin(pitch);
        M4 m;
        m.v = {c * size.x,
            0,
            -s * size.x,
            0,
            s * q * size.y,
            p * size.y,
            c * q * size.y,
            0,
            s * p * size.z,
            -q * size.z,
            c * p * size.z,
            0,
            center.x,
            center.y,
            center.z,
            1};
        return m;
    }

    inline V3 Project(const M4& m, V3 p)
    {
        const float w = m.v[3] * p.x + m.v[7] * p.y + m.v[11] * p.z + m.v[15];
        if (w <= 0)
        {
            return {99999, 99999, 2};
        }
        return {(m.v[0] * p.x + m.v[4] * p.y + m.v[8] * p.z + m.v[12]) / w,
            (m.v[1] * p.x + m.v[5] * p.y + m.v[9] * p.z + m.v[13]) / w,
            (m.v[2] * p.x + m.v[6] * p.y + m.v[10] * p.z + m.v[14]) / w};
    }

    // Reject only if the complete box lies beyond one side of the perspective frustum.
    inline bool OutsideView(const M4& view, V3 center, V3 halfExtent)
    {
        for (int axis : {0, 1})
        {
            for (float sign : {-1.f, 1.f})
            {
                const float x = view.v[3] + sign * view.v[axis];
                const float y = view.v[7] + sign * view.v[4 + axis];
                const float z = view.v[11] + sign * view.v[8 + axis];
                const float distance = x*center.x + y*center.y + z*center.z + view.v[15] + sign*view.v[12 + axis];
                if (distance + std::abs(x)*halfExtent.x + std::abs(y)*halfExtent.y + std::abs(z)*halfExtent.z < 0)
                    return true;
            }
        }
        return false;
    }

    inline bool SegmentHitsBox(V3 start, V3 end, V3 center, V3 size)
    {
        float entry = 0, exit = 1;
        const float a[] = {start.x, start.y, start.z};
        const float b[] = {end.x, end.y, end.z};
        const float c[] = {center.x, center.y, center.z};
        const float s[] = {size.x, size.y, size.z};
        for (int i = 0; i < 3; ++i)
        {
            const float low = c[i] - s[i] * .5f, high = c[i] + s[i] * .5f, delta = b[i] - a[i];
            if (std::abs(delta) < .00001f)
            {
                if (a[i] < low || a[i] > high)
                {
                    return false;
                }
                continue;
            }
            float near = (low - a[i]) / delta, far = (high - a[i]) / delta;
            if (near > far)
            {
                const float swap = near;
                near = far;
                far = swap;
            }
            entry = entry > near ? entry : near;
            exit = exit < far ? exit : far;
            if (entry > exit)
            {
                return false;
            }
        }
        return exit > .001f && entry < .999f;
    }

    inline M4 Camera()
    {
        return Perspective(1280.f / 720) * LookAt({220, 720, 900}, {0, 20, 0});
    }
}
