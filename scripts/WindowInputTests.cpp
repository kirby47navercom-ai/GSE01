#include "../SimpleGame/WindowInput.h"
#include "../SimpleGame/WindowOptions.h"
#include <cassert>
#include <initializer_list>

int main()
{
    using namespace WindowInput;
    for (int key = GLFW_KEY_A; key <= GLFW_KEY_Z; ++key)
    {
        assert(GameKey(key) == 'a' + key - GLFW_KEY_A);
    }
    for (int key = GLFW_KEY_0; key <= GLFW_KEY_9; ++key)
    {
        assert(GameKey(key) == '0' + key - GLFW_KEY_0);
    }
    assert(GameKey(GLFW_KEY_KP_3) == '3');
    assert(GameKey(GLFW_KEY_ENTER) == 13 && GameKey(GLFW_KEY_KP_ENTER) == 13);
    assert(GameKey(GLFW_KEY_ESCAPE) == 27 && GameKey(GLFW_KEY_TAB) == '\t');
    assert(GameKey(GLFW_KEY_SPACE) == ' ');
    assert(GameKey(GLFW_KEY_LEFT_BRACKET) == '[' && GameKey(GLFW_KEY_RIGHT_BRACKET) == ']');
    assert(GameKey(GLFW_KEY_UNKNOWN) == 0 && GameKey(GLFW_KEY_F5) == 0);
    assert(AcceptPress(GLFW_PRESS, 0));
    assert(AcceptPress(GLFW_PRESS, GLFW_MOD_SHIFT | GLFW_MOD_CAPS_LOCK));
    assert(!AcceptPress(GLFW_REPEAT, 0) && !AcceptPress(GLFW_RELEASE, 0));
    assert(!AcceptPress(GLFW_PRESS, GLFW_MOD_CONTROL));
    assert(!AcceptPress(GLFW_PRESS, GLFW_MOD_ALT));
    assert(!AcceptPress(GLFW_PRESS, GLFW_MOD_SUPER));

    const auto parse = [](std::initializer_list<const char*> args, WindowOptions& output)
    {
        return ParseWindowOptions(static_cast<int>(args.size()), args.begin(), output);
    };
    WindowOptions options;
    assert(parse({"game"}, options) && !options.seed && options.swapInterval == 0);
    assert(parse({"game", "--sandbox"}, options) && options.sandbox);
    assert(parse({"game", "--seed", "0", "--swap-interval", "1"}, options));
    assert(options.seed && *options.seed == 0 && options.swapInterval == 1);
    assert(parse({"game", "--seed", "4294967295"}, options) && *options.seed == UINT32_MAX);
    assert(!parse({"game", "--seed", "4294967296"}, options) && *options.seed == UINT32_MAX);
    assert(!parse({"game", "--seed", "-1"}, options));
    assert(!parse({"game", "--seed", "12x"}, options));
    assert(!parse({"game", "--seed", ""}, options));
    assert(!parse({"game", "--seed"}, options));
    assert(!parse({"game", "--swap-interval", "2"}, options));
    assert(!parse({"game", "--unknown"}, options));
    assert(parse({"game", "--mesh-self-test", "--swap-interval", "0"}, options));
}
