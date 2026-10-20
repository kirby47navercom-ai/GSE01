#include "../SimpleGame/CharacterAnimation.h"
#include <cassert>
#include <iostream>

World3D::V3 SkinPoint(const CharacterRig& rig, const SkinVertex& weights, World3D::V3 point, int frame)
{
    World3D::V3 result{};
    for (int i = 0; i < 4; ++i)
    {
        result = result
                 + World3D::Project(rig.poses[frame * rig.bones + static_cast<int>(weights.joints[i])], point)
                       * weights.weights[i];
    }
    return result;
}

int main()
{
    for (Vec facing : {Vec{1, 0}, Vec{-1, 0}, Vec{0, 1}, Vec{0, -1}})
    {
        const auto front = World3D::Project(World3D::Model({}, {1, 1, 1}, CharacterYaw(facing)), {0, 0, -1});
        assert(std::abs(front.x - facing.x) < .0001f && std::abs(front.z - facing.y) < .0001f);
    }
    assert(CharacterFrames(CharacterClip::Walk, .99f)[1] == 4);
    assert(CharacterFrames(CharacterClip::Attack, 1)[0] == 23 && CharacterFrames(CharacterClip::Attack, 1)[1] == 23);
    CharacterMotion motion;
    motion.ObserveAction(2, {1, 0});
    assert(motion.attackTime == 0);
    motion.Update({0, 0}, .1f);
    motion.Update({0, 10}, .1f);
    assert(motion.Clip() == CharacterClip::Walk && motion.facing.y == 1);
    motion.Update({0, 10}, .1f);
    assert(motion.Clip() == CharacterClip::Idle);
    motion.ObserveAction(0, {1, 0});
    motion.ObserveAction(.7f, {-1, 0});
    assert(motion.Clip() == CharacterClip::Attack && motion.facing.x == -1);
    motion.Update({0, 10}, .4f);
    assert(motion.Clip() == CharacterClip::Idle);
    motion.Update({1000, 1000}, .1f);
    assert(motion.speed == 0);
    motion.ObserveAction(5, {0, 1}, false);
    assert(motion.attackTime == 0);
    motion.ObserveAction(4.9f, {0, 1}, true);
    assert(motion.attackTime == 0);
    for (const char* name : {"female", "male"})
    {
        const auto base = std::filesystem::path("SimpleGame/Assets/Models") / name;
        std::vector<ModelPart> parts;
        auto file = base;
        file += L".model";
        assert(LoadCharacterModel(file, parts));
        CharacterRig rig;
        assert(LoadCharacterRig(base, parts, rig));
        float width = 0, walking = 0, attack = 0, idle = 0, handReach = 0;
        size_t handVertices = 0;
        for (size_t part = 0; part < parts.size(); ++part)
        {
            for (size_t i = 0; i < parts[part].vertices.size(); ++i)
            {
                const auto p = parts[part].vertices[i].position;
                const auto& weight = rig.skin[part][i];
                const auto rest = SkinPoint(rig, weight, p, 0);
                width = std::max(width, std::abs(rest.x));
                idle += World3D::Dot(SkinPoint(rig, weight, p, 1) - rest, SkinPoint(rig, weight, p, 1) - rest);
                const auto stride = SkinPoint(rig, weight, p, 7) - SkinPoint(rig, weight, p, 13);
                walking += World3D::Dot(stride, stride);
                const auto reach = SkinPoint(rig, weight, p, 20) - SkinPoint(rig, weight, p, 16);
                attack += World3D::Dot(reach, reach);
                if (p.x > .35f && p.y > .5f && p.y < .85f)
                {
                    handReach += reach.z;
                    ++handVertices;
                }
            }
        }
        std::cout << name << " bones=" << rig.bones << " idle_width=" << width * 2 << " idle=" << idle
                  << " walk=" << walking << " attack=" << attack << '\n';
        assert(width < .35f && idle > .01f && walking > 1 && attack > 1);
        assert(handVertices > 0 && handReach / handVertices < -.08f);
        CharacterRig preserved = rig;
        assert(!LoadCharacterRig(base / L"missing", parts, rig) && rig.bones == preserved.bones);
    }
    std::cout
        << "PASS: forward axes, actor motion, clip wrapping, skeletal deformation and asset validation. No graphics.\n";
}
