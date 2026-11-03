#pragma once
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace WindowInput
{
    // Gameplay uses key identities, not text/IME characters. Release maps identically
    // even if Shift, Caps Lock or the input language changes while a key is held.
    constexpr unsigned char GameKey(int key)
    {
        if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
        {
            return static_cast<unsigned char>('a' + key - GLFW_KEY_A);
        }
        if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
        {
            return static_cast<unsigned char>('0' + key - GLFW_KEY_0);
        }
        if (key >= GLFW_KEY_KP_0 && key <= GLFW_KEY_KP_9)
        {
            return static_cast<unsigned char>('0' + key - GLFW_KEY_KP_0);
        }
        switch (key)
        {
        case GLFW_KEY_SPACE:
            return ' ';
        case GLFW_KEY_ESCAPE:
            return 27;
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
            return 13;
        case GLFW_KEY_TAB:
            return '\t';
        case GLFW_KEY_BACKSPACE:
            return '\b';
        case GLFW_KEY_LEFT_BRACKET:
            return '[';
        case GLFW_KEY_RIGHT_BRACKET:
            return ']';
        default:
            return 0;
        }
    }

    constexpr bool AcceptPress(int action, int modifiers)
    {
        return action == GLFW_PRESS && !(modifiers & (GLFW_MOD_CONTROL | GLFW_MOD_ALT | GLFW_MOD_SUPER));
    }
}
