#include "stdafx.h"
#include "GameAudio.h"
#include "Game.h"
#define MA_NO_ENCODING
#define MA_NO_FLAC
#define MINIAUDIO_IMPLEMENTATION
#include "Dependencies/miniaudio/miniaudio.h"
#include <cstdio>
#include <windows.h>

namespace
{
    enum Clip { Exploration, Sentinel, Shot, Dash, Hurt, OpenPanel, Letter, Windup, Count };
    ma_engine engine{};
    ma_sound sounds[Count]{};
    bool loaded[Count]{}, ready = false, first = true, audible = false;
    int music = -1, hp = 0;
    float attack = 0, dash = 0, windup = 0;
    Panel panel = Panel::None;
    LetterChapter::Stage stage = LetterChapter::Stage::Letter;

    constexpr wchar_t SettingsKey[] = L"Software\\GSE01\\NightMail\\Audio";
    const wchar_t* const volumeNames[] = {L"Music", L"Effects"};
    int levels[] = {100, 100};
    constexpr int NextLevel(int value) { return value == 0 ? 100 : value - 25; }
    static_assert(NextLevel(100) == 75 && NextLevel(25) == 0 && NextLevel(0) == 100);
    void ApplyVolume(int clip)
    {
        const bool bgm = clip <= Sentinel;
        const float gain = bgm ? .25f : (clip == Shot ? .19f : .48f);
        ma_sound_set_volume(&sounds[clip], gain * levels[bgm ? 0 : 1] / 100.f);
    }

    void Play(int clip)
    {
        if (!loaded[clip]) return;
        ma_sound_seek_to_pcm_frame(&sounds[clip], 0);
        ma_sound_start(&sounds[clip]);
    }
}

bool GameAudio::Open(const std::filesystem::path& directory, bool offline)
{
    auto config = ma_engine_config_init();
    if (offline) { config.noDevice = MA_TRUE; config.channels = 2; config.sampleRate = 48000; }
    if (ma_engine_init(&config, &engine) != MA_SUCCESS)
    {
        std::fprintf(stderr, "[Audio] Output device unavailable.\n");
        return false;
    }
    ready = true;
    for (int i = 0; i < 2; ++i)
    {
        DWORD value = 100, bytes = sizeof(value);
        if (!offline && RegGetValueW(HKEY_CURRENT_USER, SettingsKey, volumeNames[i], RRF_RT_REG_DWORD,
            nullptr, &value, &bytes) == ERROR_SUCCESS && value <= 100 && value % 25 == 0)
            levels[i] = static_cast<int>(value);
    }
    const wchar_t* files[] = {L"exploration.mp3", L"sentinel.mp3", L"shot.wav", L"dash.wav",
        L"hurt.wav", L"open.wav", L"letter.wav", L"windup.wav"};
    static_assert(sizeof(files) / sizeof(*files) == Count);
    for (int i = 0; i < Count; ++i)
    {
        const bool bgm = i == Exploration || i == Sentinel;
        const auto path = directory / files[i];
        loaded[i] = ma_sound_init_from_file_w(&engine, path.c_str(),
            MA_SOUND_FLAG_NO_SPATIALIZATION | (bgm ? MA_SOUND_FLAG_STREAM : MA_SOUND_FLAG_DECODE),
            nullptr, nullptr, &sounds[i]) == MA_SUCCESS;
        if (!loaded[i])
        {
            std::fprintf(stderr, "[Audio] Could not load %ls\n", files[i]);
            continue;
        }
        ma_sound_set_looping(&sounds[i], bgm);
        ApplyVolume(i);
    }
    for (bool valid : loaded) if (!valid) return false;
    return true;
}

bool GameAudio::MixTestStep()
{
    float samples[800 * 2];
    return ma_engine_read_pcm_frames(&engine, samples, 800, nullptr) == MA_SUCCESS;
}

void GameAudio::Update(const Game& g, bool focused)
{
    if (!ready) return;
    if (first || focused != audible)
        ma_engine_set_volume(&engine, focused ? 1.f : 0.f);
    audible = focused;
    const int track = loaded[Sentinel] && g.BossInRange() && g.boss.hp > 0 && g.player.hp > 0 ? Sentinel : Exploration;
    if (track != music)
    {
        if (music >= 0 && loaded[music]) ma_sound_stop(&sounds[music]);
        music = track;
        Play(track);
    }
    // A loaded slot can restore HP, timers and chapter stage in one operation.
    if (!first && focused && panel != Panel::ConfirmLoad && panel != Panel::Death)
    {
        if (g.bossAwake && g.boss.windup > 0 && windup <= 0) Play(Windup);
        if (g.attack > attack) Play(Shot);
        if (g.dash > dash) Play(Dash);
        if (g.player.hp < hp) Play(Hurt);
        if (g.chapter.enabled && ((stage == LetterChapter::Stage::Letter && g.chapter.stage == LetterChapter::Stage::Route)
            || (stage == LetterChapter::Stage::Delivery && g.chapter.stage == LetterChapter::Stage::Complete)))
            Play(Letter);
        else if (g.panel != panel && g.panel != Panel::None && g.panel != Panel::Death)
            Play(OpenPanel);
    }
    first = false;
    hp = g.player.hp;
    windup = g.boss.windup;
    attack = g.attack;
    dash = g.dash;
    panel = g.panel;
    stage = g.chapter.stage;
}

int GameAudio::Volume(Channel channel)
{
    return levels[static_cast<int>(channel)];
}

void GameAudio::CycleVolume(Channel channel)
{
    if (!ready) return;
    const int index = static_cast<int>(channel);
    const DWORD value = levels[index] = NextLevel(levels[index]);
    for (int i = 0; i < Count; ++i)
        if (loaded[i] && (i <= Sentinel) == (channel == Channel::Music)) ApplyVolume(i);
    if (channel == Channel::Effects) Play(OpenPanel);
    if (RegSetKeyValueW(HKEY_CURRENT_USER, SettingsKey, volumeNames[index], REG_DWORD,
        &value, sizeof(value)) != ERROR_SUCCESS)
        std::fprintf(stderr, "[Audio] Could not persist volume setting.\n");
}

void GameAudio::Close()
{
    if (!ready) return;
    for (int i = 0; i < Count; ++i)
        if (loaded[i]) { ma_sound_uninit(&sounds[i]); loaded[i] = false; }
    ma_engine_uninit(&engine);
    ready = false;
    first = true;
    music = -1;
}
