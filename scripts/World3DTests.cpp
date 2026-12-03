#include "../SimpleGame/World3DGeometry.h"
#include <cassert>
#include <iostream>

using namespace World3D;

int main()
{
    const size_t counts[] = {36, 288, 1152, 288};
    for (size_t i = 0; i < 4; ++i)
    {
        const auto vertices = Generate(static_cast<Primitive>(i));
        assert(vertices.size() == counts[i]);
        for (const auto& vertex : vertices)
        {
            assert(std::abs(vertex.position.x) <= .501f && std::abs(vertex.position.y) <= .501f
                   && std::abs(vertex.position.z) <= .501f);
            assert(std::abs(Dot(vertex.normal, vertex.normal) - 1) < .001f);
        }
    }
    const auto camera = Camera();
    const auto clip = M4::Identity();
    assert(!OutsideView(clip, {0,0,0}, {.1f,.1f,.1f}));
    assert(!OutsideView(clip, {2,0,0}, {1,.1f,.1f})); // A boundary-crossing tile must stay visible.
    assert(OutsideView(clip, {-2,0,0}, {.1f,.1f,.1f}));
    assert(OutsideView(clip, {0,2,0}, {.1f,.1f,.1f}));
    const auto feet = Project(camera, {0, 0, 0}), head = Project(camera, {0, 56, 0});
    assert(std::abs(feet.x) < .05f && feet.z > -1 && feet.z < 1);
    assert(head.y > feet.y);
    assert(Project(camera, {100, 0, 0}).x > feet.x);
    assert(Project(camera, {0, 0, 100}).y < feet.y);
    const auto model = Model({100, 50, 200}, {80, 100, 60});
    const auto corner = Project(model, {.5f, -.5f, .5f});
    assert(corner.x == 140 && corner.y == 0 && corner.z == 230);
    const auto identity = M4::Identity() * model;
    assert(identity.v == model.v);
    assert(SegmentHitsBox({0, 40, 0}, {220, 720, 900}, {30, 80, 120}, {80, 160, 80}));
    assert(!SegmentHitsBox({0, 40, 0}, {220, 720, 900}, {-300, 80, 120}, {80, 160, 80}));
    assert(SegmentHitsBox({0, 0, -10}, {0, 0, 10}, {0, 0, 0}, {2, 2, 2}));
    assert(!SegmentHitsBox({3, 0, -10}, {3, 0, 10}, {0, 0, 0}, {2, 2, 2}));
    assert(Project(camera, {220, 720, 10000}).z > 1);
    std::cout
        << "PASS: cached mesh dimensions/normals, perspective projection, building footprint and matrix composition.\n";
}
