#pragma once
#include "CharacterModel.h"
#include "Math.h"
#include <algorithm>

enum class CharacterClip
{
    Idle,
    Walk,
    Attack
};

inline std::array<float, 4> CharacterFrames(CharacterClip clip, float phase)
{
    if (!std::isfinite(phase))
    {
        phase = 0;
    }
    const int first = clip == CharacterClip::Idle ? 0 : clip == CharacterClip::Walk ? 4 : 16;
    const int count = clip == CharacterClip::Idle ? 4 : clip == CharacterClip::Walk ? 12 : 8;
    const float time =
        clip == CharacterClip::Attack ? std::clamp(phase, 0.f, 1.f) * (count - 1) : (phase - std::floor(phase)) * count;
    const int frame = static_cast<int>(time);
    return {static_cast<float>(first + frame),
        static_cast<float>(
            first + (clip == CharacterClip::Attack ? std::min(frame + 1, count - 1) : (frame + 1) % count)),
        time - frame,
        1};
}

inline float CharacterYaw(Vec facing)
{
    // VRM 0 reference meshes face -Z; world intent is expressed relative to +Z.
    return std::atan2(facing.x, facing.y) + 3.14159265f;
}

struct CharacterMotion
{
    Vec previous{}, facing{1, 0};
    float travel = 0, speed = 0, attackTime = 0, lastActionTimer = 0;
    bool initialized = false;

    void Update(Vec position, float dt)
    {
        if (dt <= 0 || !std::isfinite(dt))
        {
            return;
        }
        const Vec delta = position - previous;
        const float distance = Length(delta);
        speed = initialized && distance < 200 ? distance / dt : 0;
        if (speed > 1.5f)
        {
            if (attackTime <= 0)
            {
                facing = Unit(delta);
            }
            travel += distance / 80.f;
        }
        previous = position;
        initialized = true;
        attackTime = std::max(0.f, attackTime - dt);
    }

    void ObserveAction(float timer, Vec direction, bool enabled = true)
    {
        if (initialized && enabled && timer > lastActionTimer + .05f)
        {
            attackTime = .35f;
            if (Length(direction) > .01f)
            {
                facing = Unit(direction);
            }
        }
        lastActionTimer = timer;
    }

    CharacterClip Clip() const
    {
        return attackTime > 0 ? CharacterClip::Attack : speed > 1.5f ? CharacterClip::Walk : CharacterClip::Idle;
    }

    float Phase(float clock) const
    {
        return attackTime > 0 ? 1 - attackTime / .35f : speed > 1.5f ? travel : clock * .25f;
    }
};

struct SkinVertex
{
    std::array<float, 4> joints{}, weights{};
};

struct CharacterRig
{
    uint32_t bones = 0;
    std::vector<World3D::M4> poses;
    std::vector<std::vector<SkinVertex>> skin;
};

static_assert(sizeof(SkinVertex) == 32 && sizeof(World3D::M4) == 64, "Animation exporter writes packed 32-bit floats");

inline bool LoadCharacterRig(
    const std::filesystem::path& base, const std::vector<ModelPart>& parts, CharacterRig& result)
{
    auto posePath = base;
    posePath += L".anim";
    std::ifstream input(posePath, std::ios::binary);
    char magic[8]{};
    uint32_t bones = 0, frames = 0;
    if (!input.read(magic, 8) || std::memcmp(magic, "RVANIM1\0", 8) || !input.read(reinterpret_cast<char*>(&bones), 4)
        || !input.read(reinterpret_cast<char*>(&frames), 4) || bones == 0 || bones > 256 || frames != 24)
    {
        return false;
    }
    CharacterRig rig;
    rig.bones = bones;
    rig.poses.resize(bones * frames);
    if (!input.read(reinterpret_cast<char*>(rig.poses.data()), rig.poses.size() * sizeof(World3D::M4)))
    {
        return false;
    }
    for (const auto& matrix : rig.poses)
    {
        for (float value : matrix.v)
        {
            if (!std::isfinite(value) || std::abs(value) > 32)
            {
                return false;
            }
        }
        if (std::abs(matrix.v[3]) + std::abs(matrix.v[7]) + std::abs(matrix.v[11]) > .001f
            || std::abs(matrix.v[15] - 1) > .001f)
        {
            return false;
        }
    }
    if (input.peek() != std::char_traits<char>::eof())
    {
        return false;
    }
    auto skinPath = base;
    skinPath += L".skin";
    std::ifstream skin(skinPath, std::ios::binary);
    uint32_t count = 0;
    if (!skin.read(magic, 8) || std::memcmp(magic, "RVSKIN1\0", 8) || !skin.read(reinterpret_cast<char*>(&count), 4)
        || count != parts.size())
    {
        return false;
    }
    for (const auto& part : parts)
    {
        uint32_t vertices = 0;
        if (!skin.read(reinterpret_cast<char*>(&vertices), 4) || vertices != part.vertices.size())
        {
            return false;
        }
        std::vector<SkinVertex> data(vertices);
        if (!skin.read(reinterpret_cast<char*>(data.data()), data.size() * sizeof(SkinVertex)))
        {
            return false;
        }
        for (const auto& vertex : data)
        {
            float sum = 0;
            for (int i = 0; i < 4; ++i)
            {
                const float joint = vertex.joints[i], weight = vertex.weights[i];
                if (!std::isfinite(joint) || joint < 0 || joint >= bones || joint != std::floor(joint)
                    || !std::isfinite(weight) || weight < 0 || weight > 1)
                {
                    return false;
                }
                sum += weight;
            }
            if (std::abs(sum - 1) > .001f)
            {
                return false;
            }
        }
        rig.skin.push_back(std::move(data));
    }
    if (skin.peek() != std::char_traits<char>::eof())
    {
        return false;
    }
    result = std::move(rig);
    return true;
}
