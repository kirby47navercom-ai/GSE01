#pragma once
#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>

struct WindowOptions
{
    std::optional<uint32_t> seed;
    int swapInterval = 0;
    bool performanceMode = false, fullHD = false;
    bool sandbox = false, monitor = false, profile = false, frameLog = false;
};

inline bool ParseWindowOptions(int argc, const char* const* argv, WindowOptions& output)
{
    WindowOptions parsed;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view option = argv[i];
        if (option == "--frame-log" || option == "--monitor" || option == "--profile")
        {
            if (option == "--frame-log") parsed.frameLog = true;
            else if (option == "--monitor") parsed.monitor = true;
            else parsed.profile = true;
            continue;
        }
        if (option == "--1080p") { parsed.fullHD = true; continue; }
        if (option == "--performance")
        {
            parsed.performanceMode = true;
            continue;
        }
        if (option == "--sandbox")
        {
            parsed.sandbox = true;
            continue;
        }
        if (option == "--bloom-self-test" || option == "--mesh-self-test")
        {
            continue;
        }
        if ((option != "--seed" && option != "--swap-interval") || i + 1 >= argc)
        {
            return false;
        }
        const std::string_view value = argv[++i];
        uint32_t number = 0;
        const auto result = std::from_chars(value.data(), value.data() + value.size(), number);
        if (result.ec != std::errc{} || result.ptr != value.data() + value.size()
            || (option == "--swap-interval" && number > 1))
        {
            return false;
        }
        if (option == "--seed")
        {
            parsed.seed = number;
        }
        else
        {
            parsed.swapInterval = static_cast<int>(number);
        }
    }
    output = parsed;
    return true;
}
