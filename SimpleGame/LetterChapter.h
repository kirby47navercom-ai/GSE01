#pragma once
#include "Math.h"

namespace LetterChapter
{
    enum class Stage
    {
        Letter,
        Route,
        Road,
        Delivery,
        Complete
    };
    enum class Route
    {
        None,
        Shop,
        Night
    };
    enum class Rune
    {
        None,
        Split,
        Return
    };
    enum class Cause
    {
        Unknown,
        Beast,
        Raider,
        Sentinel,
        Abandoned
    };

    struct Run
    {
        bool enabled = false;
        Stage stage = Stage::Letter;
        Route route = Route::None;
        Rune rune = Rune::None;
        bool runeReady = false;
        bool postboxClue = false;
        bool hiddenMail = false; // Archive/appearance unlock, never a stat bonus.
        int heardSignals = 0;
        float recovery = 0;
    };

    inline constexpr Vec Sender{135, 420}, Shop{550, 340}, Night{350, -220};
    inline constexpr Vec Postbox{350, -8540}, Sentinel{350, -12420}, Archive{350, -13660};
    inline constexpr Vec Relays[] = {{350, -1920}, {350, -5120}, {350, -8320}};
    inline constexpr int ArchiveLimit = 4096;
    inline constexpr float ForkGate = -800, ArchiveGate = -12600;

    inline constexpr bool Contains(Vec p)
    {
        return p.x >= 16 && p.x <= 624 && p.y >= -14060 && p.y <= 570;
    }

    const wchar_t* RuneName(Rune rune);
    const wchar_t* RouteName(Route route);
    const wchar_t* CauseName(Cause cause);
}
