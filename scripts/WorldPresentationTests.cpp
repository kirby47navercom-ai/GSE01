#include "../SimpleGame/WorldPresentation.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace WorldPresentation;
    for (const auto& profile : BuildingFeet)
    {
        for (float width : {120.f, 140.f, 210.f})
        {
            for (float depth : {90.f, 150.f, 160.f})
            {
                const Vec fl{100, 200}, fr{100 + width, 200}, bl{100 - .28f * depth, 200 - .52f * depth};
                assert(Length(MapBuildingPoint(profile.frontLeft, profile, fl, fr, bl) - fl) < .001f);
                assert(Length(MapBuildingPoint(profile.frontRight, profile, fl, fr, bl) - fr) < .001f);
                assert(Length(MapBuildingPoint(profile.backLeft, profile, fl, fr, bl) - bl) < .001f);
                const Vec backRight = profile.frontRight + profile.backLeft - profile.frontLeft;
                assert(Length(MapBuildingPoint(backRight, profile, fl, fr, bl) - (fr + bl - fl)) < .001f);
            }
        }
    }
    std::array<Rect, 64> occupied{};
    size_t count = 0;
    int visible = 0;
    for (int i = 0; i < 20; ++i)
    {
        Rect placed{};
        const size_t before = count;
        if (PlaceLabel({640, 360}, 220, 58, occupied, count, placed))
        {
            ++visible;
            assert(placed.x >= 16 && placed.x + placed.w <= 1264);
            assert(placed.y >= 16 && placed.y + placed.h <= 704);
            for (size_t j = 0; j < before; ++j)
            {
                assert(!placed.Overlaps(occupied[j]));
            }
        }
    }
    assert(visible > 1 && visible < 20);
    for (Vec anchor : {Vec{-1000, -1000}, Vec{3000, 3000}})
    {
        count = 0;
        Rect placed{};
        assert(PlaceLabel(anchor, 220, 58, occupied, count, placed));
        assert(placed.x >= 16 && placed.x + placed.w <= 1264);
        assert(placed.y >= 16 && placed.y + placed.h <= 704);
    }
    count = occupied.size();
    Rect placed{};
    assert(!PlaceLabel({640, 360}, 220, 58, occupied, count, placed));
    assert(HeroHeight < MonsterHeight && MonsterHeight < BossHeight);
    std::cout << "PASS: collision-corner alignment, relative scale, label packing/bounds/capacity. No graphics.\n";
}
