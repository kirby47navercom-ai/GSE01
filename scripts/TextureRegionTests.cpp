#include "../SimpleGame/TextureRegion.h"
#include <cassert>
#include <iostream>

int main()
{
    std::vector<unsigned char> rgba(8 * 8 * 4, 0);
    auto full = FindTextureRegion(rgba, 8, 8, false);
    assert(full.left == 0 && full.top == 0 && full.right == 8 && full.bottom == 8);
    auto empty = FindTextureRegion(rgba, 8, 8, true);
    assert(empty.right == 0 && empty.bottom == 0);
    rgba[(4 * 8 + 3) * 4 + 3] = 255;
    auto cropped = FindTextureRegion(rgba, 8, 8, true);
    assert(cropped.left == 2 && cropped.top == 3 && cropped.right == 5 && cropped.bottom == 6);
    full = FindTextureRegion(rgba, 8, 8, false);
    assert(full.right == 8 && full.bottom == 8 && full.left == 0 && full.top == 0);
    assert(FindTextureRegion({}, 8, 8, false).right == 0);
    assert(FindTextureRegion(rgba, 0, 8, false).right == 0);
    std::cout
        << "PASS: transparent model texture accepted, UV canvas preserved, sprite trimming retained, invalid buffer rejected.\n";
}
