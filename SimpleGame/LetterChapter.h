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
        Complete, Replies, Address, Twins, Report, Closed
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
        Abandoned, Gemini
    };

    struct Run
    {
        bool enabled = false;
        Stage stage = Stage::Letter;
        Route route = Route::None;
        Rune rune = Rune::None;
        bool runeReady = false, preciseRune = false;
        bool postboxClue = false;
        bool hiddenMail = false; // Archive/appearance unlock, never a stat bonus.
        int heardSignals = 0;
        Vec impactAim{};
        float impactTime = 0;
        int impactSeal = 0;
        int stampStep = 0; // 0 simultaneous, 1 first seal, 2 following seal.
        float recovery = 0;
        int address = -1;
        bool forwarded = false;
    };

    inline constexpr Vec Sender{135, 420}, Shop{550, 340}, Night{350, -220};
    inline constexpr Vec Postbox{350, -8540}, Sentinel{350, -12420}, Archive{350, -13660};
    inline constexpr Vec Relays[] = {{350, -1920}, {350, -5120}, {350, -8320}};
    inline constexpr float TwinOffset = 80.f, TwinRadius = 56.f;
    inline constexpr int PatrolRow = -6, SupplyRow = -11;
    inline constexpr Vec SupplyCache{180, SupplyRow * 640.f + 550};
    inline constexpr int ArchiveLimit = 4096;
    inline constexpr bool ContainsCell(int x, int y)
    {
        return x >= -27 && x <= 27 && y >= -25 && y <= 25;
    }

    const wchar_t* RuneName(Rune rune);
    const wchar_t* RouteName(Route route);
    const wchar_t* CauseName(Cause cause);
}
