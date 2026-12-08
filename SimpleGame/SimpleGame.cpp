/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software under the What The Hell License.
This program is distributed WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Renderer.h"
#include "Game.h"
#include "GameScene.h"
#include "GameAudio.h"
#include "Monitoring.h"
#include "GltfAsset.h"
#include "WindowInput.h"
#include "WindowOptions.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <future>
#include <iomanip>
#include <locale>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>

namespace
{
    constexpr wchar_t DisplaySettingsKey[] = L"Software\\GSE01\\NightMail\\Display";
    std::unique_ptr<Renderer> renderer;
    Game game;
    SceneContext sceneContext{game};
    std::unique_ptr<GameScene> scene;
    bool closing = false;
    GLFWwindow* window = nullptr;
    bool highResolutionTimer = false;
    HANDLE frameTimer = nullptr;
    auto lastTime = std::chrono::steady_clock::now();
    double accumulator = 0;
    std::ofstream profileLog;
    std::ofstream societyLog;
    Monitoring monitoring;
    float lastSocietyLog = -1;
    bool consoleFrameLog = false;
    double previousLogMs = 0;
    uint64_t frameNumber = 0;
    double lastFrameMs = 0, lastDrawMs = 0;
    double lastUpdateMs = 0, lastMonitorMs = 0;
    unsigned lastSteps = 0;
    auto lastRender = std::chrono::steady_clock::now();
    int windowWidth = 1280, windowHeight = 720;

    HANDLE logConsole = INVALID_HANDLE_VALUE;

    bool WriteLog(const std::wstring& message)
    {
        if (logConsole == INVALID_HANDLE_VALUE)
        {
            OutputDebugStringW(message.c_str());
            return false;
        }
        size_t offset = 0;
        while (offset < message.size())
        {
            DWORD written = 0;
            const DWORD count = static_cast<DWORD>(std::min<size_t>(message.size() - offset, 16384));
            if (!WriteConsoleW(logConsole, message.data() + offset, count, &written, nullptr) || !written)
            {
                OutputDebugStringW(message.c_str());
                return false;
            }
            offset += written;
        }
        return true;
    }

    bool OpenLogConsole()
    {
        if (logConsole != INVALID_HANDLE_VALUE)
        {
            return true;
        }
        // Own the native sink: CRT stdout/stderr may be invalid under an IDE or detached launch.
        FreeConsole();
        if (!AllocConsole())
        {
            OutputDebugStringW(L"[Render] AllocConsole failed; CSV logging remains available.\n");
            return false;
        }
        FILE* output = nullptr;
        FILE* errors = nullptr;
        const errno_t outputResult = freopen_s(&output, "CONOUT$", "w", stdout);
        const errno_t errorResult = freopen_s(&errors, "CONOUT$", "w", stderr);
        // Open AFTER CRT rebinding, which can close stale inherited native handles.
        logConsole = CreateFileW(L"CONOUT$",
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr);
        if (logConsole == INVALID_HANDLE_VALUE)
        {
            OutputDebugStringW(L"[Render] Cannot open CONOUT$; CSV logging remains available.\n");
            return false;
        }
        SetStdHandle(STD_OUTPUT_HANDLE, logConsole);
        SetStdHandle(STD_ERROR_HANDLE, logConsole);
        std::cout.clear();
        std::wcout.clear();
        std::cerr.clear();
        std::wcerr.clear();
        SetConsoleTitleW(L"PROJECT 13 | Render profiling");
        const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
        DWORD inputMode = 0;
        if (GetConsoleMode(input, &inputMode))
        {
            // Selecting console text must not suspend synchronous per-frame logging and the game thread.
            SetConsoleMode(input, (inputMode | ENABLE_EXTENDED_FLAGS) & ~ENABLE_QUICK_EDIT_MODE);
        }
        if (const HWND consoleWindow = GetConsoleWindow())
        {
            ShowWindow(consoleWindow, SW_SHOW);
        }
        if (outputResult || errorResult)
        {
            WriteLog(L"[Render] CRT stream unavailable; native console sink remains active.\r\n");
        }
        return WriteLog(L"[Render] Console ready. Per-frame draw calls and FPS follow.\r\n");
    }

    void Display()
    {
        if (!renderer || !scene || closing)
        {
            return;
        }
        const auto start = std::chrono::steady_clock::now();
        static auto previous = start;
        static double elapsed = 0, renderElapsed = 0;
        static unsigned frames = 0;
        const double interval = std::chrono::duration<double>(start - previous).count();
        previous = start;
        renderer->profileFrame = profileLog.is_open() ? frameNumber + 1 : 0;
        scene->Draw(static_cast<float>(accumulator * 60));
        renderer->profileFrame = 0;
        const auto swapStart = std::chrono::steady_clock::now();
        glfwSwapBuffers(window);
        const auto drawEnd = std::chrono::steady_clock::now();
        const double drawMs = std::chrono::duration<double, std::milli>(drawEnd - start).count();
        lastFrameMs = interval * 1000;
        lastDrawMs = drawMs;
        lastRender = drawEnd;
        // Include swap/vsync wait, but do not claim this is GPU execution time.
        if (interval > 0)
        {
            elapsed += interval;
            renderElapsed += drawMs / 1000;
            ++frames;
        }
        if (elapsed >= .5)
        {
            const auto& stats = renderer->Stats();
            const auto number = [](double value)
            {
                return SceneStyle::Decimal(static_cast<float>(value));
            };
            sceneContext.debugLines = {
                L"FPS " + number(frames / elapsed) + L"  |  " + number(elapsed * 1000 / frames) + L" ms",
                L"CPU draw+swap " + number(renderElapsed * 1000 / frames) + L" ms",
                L"Draw calls " + std::to_wstring(stats.DrawCalls()),
                L"World " + std::to_wstring(stats.worldCalls) + L" / Post " + std::to_wstring(stats.postCalls)
                    + L" / UI " + std::to_wstring(stats.uiCalls),
                L"Instances " + std::to_wstring(stats.instances),
                L"Triangles " + std::to_wstring(stats.triangles),
                L"Instance upload " + number(stats.uploadBytes / 1024.0) + L" KiB"};
            elapsed = 0;
            renderElapsed = 0;
            frames = 0;
        }
        // Write directly: locale conversion failures on another stream must not silence frame logs.
        const auto& stats = renderer->Stats();
        ++frameNumber;
        const auto logStart = std::chrono::steady_clock::now();
        if (societyLog.is_open()
            && (lastSocietyLog < 0 || game.societyTime < lastSocietyLog || game.societyTime - lastSocietyLog >= 1))
        {
            lastSocietyLog = game.societyTime;
            for (const auto& npc : game.residents)
            {
                societyLog << frameNumber << ',' << game.societyTime << ',' << npc.id << ','
                           << static_cast<int>(npc.job) << ',' << static_cast<int>(npc.intent) << ',' << npc.body.pos.x
                           << ',' << npc.body.pos.y << ',' << npc.body.hp << ',' << npc.maxHp << ',' << npc.wealth
                           << ',' << npc.goods << ',' << npc.insight << ',' << npc.raidWeight << ',' << npc.hostility
                           << ',' << game.dreamEnding << ',' << game.societyEvents << '\n';
            }
            societyLog.flush();
            if (!societyLog)
            {
                WriteLog(L"[Society] Log write failed.\r\n");
                societyLog.close();
            }
        }
        if (consoleFrameLog)
        {
            WriteLog(L"[Render] frame=" + std::to_wstring(frameNumber) + L" draw_calls="
                     + std::to_wstring(stats.DrawCalls()) + L" world=" + std::to_wstring(stats.worldCalls) + L" post="
                     + std::to_wstring(stats.postCalls) + L" ui=" + std::to_wstring(stats.uiCalls) + L" fps="
                     + (interval > 0 ? std::to_wstring(1.0 / interval) : L"N/A") + L" shadow="
                     + std::to_wstring(stats.shadowCalls) + L"\r\n");
        }
        if (profileLog.is_open())
        {
            profileLog << frameNumber << ',' << interval * 1000 << ',';
            if (interval > 0)
            {
                profileLog << 1.0 / interval;
            }
            profileLog << ',' << drawMs << ',' << previousLogMs << ',' << stats.DrawCalls() << ',' << stats.worldCalls
                       << ',' << stats.postCalls << ',' << stats.uiCalls << ',' << stats.instances << ','
                       << stats.triangles << ',' << stats.uploadBytes << ',' << stats.maxBatch << ','
                       << stats.materialBreaks << ',' << stats.capacityBreaks << ',' << stats.explicitFlushes << ','
                       << stats.immediateFlushes << ',' << stats.textHits << ',' << stats.textMisses << ','
                       << stats.textEvictions << ',' << stats.meshCreates << ',' << renderer->batching << ','
                       << consoleFrameLog << ',' << renderer->post.enabled << ',' << renderer->post.bloom << ','
                       << renderer->post.edgeBlur << ',' << static_cast<int>(game.panel) << ',' << game.player.pos.x
                       << ',' << game.player.pos.y << ',' << game.active.size() << ',' << sceneContext.showDebugStats
                       << ',' << game.seed << ',' << windowWidth << ',' << windowHeight << ','
                       << sceneContext.useCharacterArt << ',' << renderer->post.exposure << ',' << stats.shadowCalls
                       << ',' << lastUpdateMs << ',' << lastMonitorMs << ',' << lastSteps << ','
                       << std::chrono::duration<double, std::milli>(swapStart - start).count() << ','
                       << std::chrono::duration<double, std::milli>(drawEnd - swapStart).count() << ','
                       << (game.chapter.enabled ? static_cast<int>(game.chapter.stage) : -1) << ','
                       << static_cast<int>(game.chapter.route) << ',' << game.residentQueries << ','
                       << game.residentCandidates << ',' << stats.gpuSampleFrame << ',' << stats.gpuShadowMs
                       << ',' << stats.gpuWorldMs << ',' << stats.gpuPostMs << '\n';
            if (frameNumber % 120 == 0)
            {
                profileLog.flush();
            }
            if (!profileLog)
            {
                WriteLog(L"[Profile] File write failed; console logging remains available.\r\n");
                profileLog.close();
            }
        }
        previousLogMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - logStart).count();
    }

    std::future<bool> saveTask;
    void FinishSave(bool wait)
    {
        if (!saveTask.valid() || (!wait && saveTask.wait_for(std::chrono::seconds(0)) != std::future_status::ready)) return;
        bool ok = false;
        try { ok = saveTask.get(); } catch (const std::exception&) {}
        game.slotStatus = game.message = ok ? L"저장 완료" : L"저장 실패 · 파일 크기, 경로와 디스크 공간을 확인하세요.";
        game.messageTime = 6;
    }

    void Tick()
    {
        if (closing)
        {
            return;
        }
        FinishSave(false);
        const bool focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
        if (!focused)
        {
            game.ClearInput();
        }
        const auto now = std::chrono::steady_clock::now();
        accumulator += (std::min)(.1, std::chrono::duration<double>(now - lastTime).count());
        lastTime = now;
        lastSteps = 0;
        while (accumulator >= 1.0 / 60)
        {
            scene->Update(1.f / 60);
            GameAudio::Update(game, focused);
            accumulator -= 1.0 / 60;
            ++lastSteps;
        }
        const auto monitorStart = std::chrono::steady_clock::now();
        lastUpdateMs = std::chrono::duration<double, std::milli>(monitorStart - now).count();
        // Visibility may suppress Display; simulation and JSON publication must not depend on it.
        const auto& stats = renderer->Stats();
        const double renderAgeMs = std::chrono::duration<double, std::milli>(now - lastRender).count();
        if (!monitoring.Publish(game, stats, frameNumber, lastFrameMs, lastDrawMs, renderAgeMs, focused))
        {
            WriteLog(L"[Monitor] JSON export failed; check Logs permissions and disk space.\r\n");
        }
        lastMonitorMs =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - monitorStart).count();
    }

    void KeyDown(unsigned char key)
    {
        if (game.panel == Panel::Pause && (key == '1' || key == '2'))
        {
            GameAudio::CycleVolume(key == '1' ? GameAudio::Channel::Music : GameAudio::Channel::Effects);
            return;
        }
        if (renderer && !game.showSociety && (key == '[' || key == ']'))
        {
            renderer->post.exposure = std::clamp(renderer->post.exposure + (key == ']' ? .1f : -.1f), .25f, 3.f);
            sceneContext.showPostSettings = true;
            return;
        }
        game.Press(key);
        GameAudio::Update(game, glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE);
        if (scene) scene->InputChanged();
    }

    void Special(int key)
    {
        if (renderer)
        {
            auto& post = renderer->post;
            if (key == GLFW_KEY_F1)
            {
                post.enabled = !post.enabled;
            }
            if (key == GLFW_KEY_F2)
            {
                post.bloom = !post.bloom;
            }
            if (key == GLFW_KEY_F3)
            {
                post.vignette = !post.vignette;
            }
            if (key == GLFW_KEY_F4)
            {
                post.edgeBlur = !post.edgeBlur;
            }
            if (key == GLFW_KEY_F6)
            {
                sceneContext.showPostSettings = !sceneContext.showPostSettings;
            }
            if (key == GLFW_KEY_F7)
            {
                sceneContext.screenShake = !sceneContext.screenShake;
                const DWORD value = sceneContext.screenShake;
                RegSetKeyValueW(HKEY_CURRENT_USER, DisplaySettingsKey, L"ScreenShake", REG_DWORD, &value, sizeof(value));
            }
            if (key == GLFW_KEY_F8)
            {
                post = PostSettings{};
                sceneContext.useCharacterArt = true;
            }
            if (key == GLFW_KEY_F10)
            {
                sceneContext.showDebugStats = !sceneContext.showDebugStats;
                if (scene) scene->InputChanged();
            }
            if (key == GLFW_KEY_F11)
            {
                renderer->batching = !renderer->batching;
                WriteLog(renderer->batching ? L"[Profile] batching ON\r\n" : L"[Profile] immediate submission ON\r\n");
            }
            if (key == GLFW_KEY_F12)
            {
                consoleFrameLog = !consoleFrameLog;
                if (consoleFrameLog && logConsole == INVALID_HANDLE_VALUE) OpenLogConsole();
                WriteLog(consoleFrameLog ? L"[Profile] console frames ON\r\n"
                                         : L"[Profile] console frames OFF; file logging continues\r\n");
            }
            if ((key >= GLFW_KEY_F1 && key <= GLFW_KEY_F4) || key == GLFW_KEY_F7 || key == GLFW_KEY_F8)
            {
                sceneContext.showPostSettings = true;
            }
        }
        if (key == GLFW_KEY_F5)
        {
            FinishSave(false);
            if (saveTask.valid()) return;
            try
            {
                saveTask = std::async(std::launch::async, [snapshot = game]() { return snapshot.Save(snapshot.savePath); });
                game.slotStatus = game.message = L"저장 중…";
            }
            catch (const std::exception&) { game.slotStatus = game.message = L"저장을 시작하지 못했어요."; }
            game.messageTime = 6;
        }
        if (key == GLFW_KEY_F9)
        {
            FinishSave(true);
            game.RequestLoad();
            if (scene) scene->InputChanged();
        }
    }

    void Keyboard(GLFWwindow*, int key, int, int action, int modifiers)
    {
        const unsigned char mapped = WindowInput::GameKey(key);
        // Release must never depend on modifiers, or Alt-Tab/Ctrl can leave keys held.
        if (action == GLFW_RELEASE)
        {
            if (mapped)
            {
                game.Release(mapped);
            }
            return;
        }
        if (!WindowInput::AcceptPress(action, modifiers))
        {
            return;
        }
        if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F12)
        {
            Special(key);
        }
        else if (mapped)
        {
            KeyDown(mapped);
        }
    }

    void Resize(GLFWwindow*, int w, int h)
    {
        if (windowWidth == w && windowHeight == h)
        {
            return;
        }
        windowWidth = w;
        windowHeight = h;
        // Minimized windows can report zero pixels; retain the last valid GPU targets.
        if (renderer && w > 0 && h > 0)
        {
            renderer->Resize(w, h);
        }
    }

    void PauseBackgroundGame()
    {
        game.ClearInput();
        if (game.panel == Panel::None) game.panel = Panel::Pause;
        if (scene) scene->InputChanged();
    }

    void Focus(GLFWwindow*, int focused)
    {
        if (!focused) PauseBackgroundGame();
    }

    void Iconify(GLFWwindow*, int iconified)
    {
        if (iconified) PauseBackgroundGame();
    }

    void WindowError(int code, const char* description)
    {
        // GLFW descriptions are UTF-8. Preserve the original diagnostic on stderr.
        std::fprintf(stderr, "[GLFW] error %d: %s\n", code, description ? description : "unknown");
        WriteLog(L"[GLFW] Window/context error " + std::to_wstring(code) + L"; see stderr.\r\n");
    }

using FrameClock = std::chrono::steady_clock;
    FrameClock::time_point NextFrame(FrameClock::time_point previous, FrameClock::time_point start, bool active)
    {
        // Carry scheduler overshoot forward. Drop missed deadlines after a stall.
        const auto period = active ? std::chrono::milliseconds(6) : std::chrono::milliseconds(8);
        return start - previous >= period ? start + period : previous + period;
    }

    void WaitForFrame(FrameClock::time_point deadline)
    {
        const double wait = std::chrono::duration<double>(deadline - FrameClock::now()).count();
        if (wait > 0 && frameTimer)
        {
            LARGE_INTEGER due{};
            due.QuadPart = -(std::max)(1LL, static_cast<long long>(wait * 10000000));
            if (SetWaitableTimer(frameTimer, &due, 0, nullptr, nullptr, FALSE) &&
                MsgWaitForMultipleObjectsEx(1, &frameTimer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE) != WAIT_FAILED)
            {
                glfwPollEvents();
                return;
            }
        }
        if (wait > 0)
            glfwWaitEventsTimeout((std::max)(.001, wait));
        else
            glfwPollEvents();
    }

    #include "HiddenPlaytest.inl"

    void Close()
    {
        closing = true;
        FinishSave(true);
        GameAudio::Close();
        scene.reset();
        sceneContext.renderer = nullptr;
        // Release GPU resources while the window's context still exists.
        renderer.reset();
        if (window)
        {
            glfwDestroyWindow(window);
            window = nullptr;
        }
        glfwTerminate();
        if (frameTimer) { CloseHandle(frameTimer); frameTimer = nullptr; }
        if (highResolutionTimer)
        {
            timeEndPeriod(1);
            highResolutionTimer = false;
        }
        profileLog.close();
        societyLog.close();
        monitoring.Close();
        if (logConsole != INVALID_HANDLE_VALUE)
        {
            CloseHandle(logConsole);
            logConsole = INVALID_HANDLE_VALUE;
        }
    }
}

int main(int argc, char** argv)
{
    if (argc > 1 && std::string(argv[1]) == "--asset-self-test")
    {
        wchar_t executable[32768]{};
        const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
        if (!length || length >= 32768)
        {
            return 1;
        }
        auto models = std::filesystem::path(executable).parent_path() / L"Assets" / L"Models";
        if (argc > 2)
        {
            int argumentCount = 0;
            LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
            if (!arguments || argumentCount < 3)
            {
                if (arguments)
                {
                    LocalFree(arguments);
                }
                return 1;
            }
            models = arguments[2];
            LocalFree(arguments);
        }
        return Assets::RunModelAssetTests(models);
    }
    if (argc > 1 && std::string(argv[1]) == "--dream-self-test")
    {
        return RunDreamWorldTests();
    }
    if (argc > 1 && std::string(argv[1]) == "--console-self-test")
    {
        if (!OpenLogConsole())
        {
            return 1;
        }
        // Regression: Unicode output and a failed C++ stream must not silence the console sink.
        std::wcout.setstate(std::ios::badbit);
        const HANDLE savedOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        SetStdHandle(STD_OUTPUT_HANDLE, INVALID_HANDLE_VALUE);
        const bool logged = WriteLog(L"[Console test] 한글 경로 출력 확인\r\n")
                            && WriteLog(L"[Console test] PASS: output is independent of wcout state.\r\n");
        std::wcout.clear();
        SetStdHandle(STD_OUTPUT_HANDLE, savedOutput);
        if (!logged)
        {
            return 1;
        }
        MessageBoxW(nullptr,
            L"Check the Render profiling console for the Console ready message, then press OK.",
            L"Console visibility check",
            MB_OK);
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--scene-self-test")
    {
        return RunSceneGraphTests();
    }
    if (argc > 1 && std::string(argv[1]) == "--self-test")
    {
        const int sceneResult = RunSceneGraphTests();
        return sceneResult ? sceneResult : RunSelfTests();
    }
    if (argc > 1 && std::string(argv[1]) == "--letter-self-test")
    {
        return RunLetterChapterTests();
    }
    const bool bloomSelfTest = argc > 1 && std::string(argv[1]) == "--bloom-self-test";
    const bool meshSelfTest = argc > 1 && std::string(argv[1]) == "--mesh-self-test";
    const bool pacedTest = argc > 1 && std::string_view(argv[1]) == "--paced-playtest";
    const bool hiddenTest = pacedTest || (argc > 1 && std::string_view(argv[1]) == "--hidden-playtest");
    WindowOptions options;
    if (!ParseWindowOptions(argc - (hiddenTest ? 1 : 0), argv + (hiddenTest ? 1 : 0), options))
    {
        std::fprintf(stderr, "Usage: SimpleGame [--1080p] [--performance] [--monitor] [--profile] [--frame-log] [--sandbox] [--seed uint32] [--swap-interval 0|1]\n");
        return 1;
    }
    // Keep self-test stdout available for command-line redirection and automation.

    const auto now = static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    game = Game(options.seed.value_or(static_cast<uint32_t>(now ^ (now >> 32))));
    if (options.frameLog && !hiddenTest)
        consoleFrameLog = OpenLogConsole();
    if (!options.sandbox && !bloomSelfTest && !meshSelfTest)
    {
        game.StartLetterChapter();
    }
    wchar_t executable[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768)
    {
        std::cerr << "Cannot locate executable directory.\n";
        return 1;
    }
    const auto directory = std::filesystem::path(executable).parent_path();
    game.savePath = directory / L"Saves" / (game.chapter.enabled ? L"letter-chapter-v6.txt" : L"dream-world-v3.txt");

    std::filesystem::path qaDirectory;
    if (hiddenTest)
    {
        qaDirectory = std::filesystem::temp_directory_path() / ("nightmail-playtest-" + std::to_string(now));
        std::filesystem::create_directories(qaDirectory);
        game.savePath = qaDirectory / "test-slot.txt";
        std::cout << "Playtest: " << qaDirectory.u8string() << std::endl;
        if (options.frameLog)
        {
            // The test launcher owns a private hidden console. Never attach to another process.
            logConsole = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                nullptr, OPEN_EXISTING, 0, nullptr);
            if (logConsole == INVALID_HANDLE_VALUE) return 1;
            consoleFrameLog = true;
        }
    }
    glfwSetErrorCallback(WindowError);
    if (!glfwInit())
    {
        Close();
        return 1;
    }
    // GLFW does not request a Windows timer period. Without this, an 8 ms
    // event wait can become ~15.6 ms on some systems. Always balance at shutdown.
    frameTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_MODIFY_STATE | SYNCHRONIZE);
    highResolutionTimer = timeBeginPeriod(1) == TIMERR_NOERROR;
    if (!highResolutionTimer)
    {
        WriteLog(L"[GLFW] 1 ms timer unavailable; frame pacing may be coarser.\r\n");
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_SAMPLES, 0);
    // Avoid changing the render target/viewport contract to logical (DPI-scaled) pixels.
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_FALSE);
    if (hiddenTest)
    {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
        glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
    }
    window = glfwCreateWindow(options.fullHD ? 1920 : 1280, options.fullHD ? 1080 : 720, "PROJECT 13 | Reverie Village | Dream World", nullptr, nullptr);
    if (!window)
    {
        Close();
        return 1;
    }
    glfwMakeContextCurrent(window);
    // Do not silently add a 60/30 FPS vsync cap during the framework migration.
    glfwSwapInterval(options.swapInterval);
    glewExperimental = GL_TRUE;
    const GLenum status = glewInit();
    if (status != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 required. " << glewGetErrorString(status) << "\n";
        Close();
        return 1;
    }
    while (glGetError() != GL_NO_ERROR)
    {
    }
    WriteLog(L"[Startup] Initialize renderer.\r\n");
    renderer = std::make_unique<Renderer>(directory / L"Shaders");
    renderer->performanceMode = options.performanceMode;
    if (options.performanceMode) renderer->post.enabled = false;
    if (!renderer->IsInitialized() || !renderer->Is3DReady())
    {
        if (!hiddenTest) MessageBoxW(nullptr,
            L"렌더러 초기화 실패. 실행 파일 옆 Shaders 및 Assets/Models 리소스와 콘솔의 실패 경로를 확인해주세요.",
            L"PROJECT 13",
            MB_OK | MB_ICONERROR);
        Close();
        return 1;
    }
    glfwGetFramebufferSize(window, &windowWidth, &windowHeight);
    renderer->Resize((std::max)(1, windowWidth), (std::max)(1, windowHeight));
    if (bloomSelfTest || meshSelfTest)
    {
        const bool passed = meshSelfTest ? renderer->CheckMeshes() : renderer->CheckBloom();
        Close();
        return passed ? 0 : 1;
    }
    const auto logDirectory = hiddenTest ? qaDirectory : directory / L"Logs";
    std::error_code logError;
    if (options.monitor || options.profile)
        std::filesystem::create_directories(logDirectory, logError);
    const auto sessionName = L"render-" + std::to_wstring(now) + L"-" + std::to_wstring(GetCurrentProcessId());
    const auto profilePath = logDirectory / (sessionName + L".csv");
    if (options.profile || options.monitor) profileLog.open(profilePath);
    if (options.monitor)
    {
        societyLog.open(logDirectory / (sessionName + L"-society.csv"));
        monitoring.Open(logDirectory, sessionName);
        WriteLog(L"[Monitor] JSON snapshot: " + (logDirectory / L"monitor-state.json").wstring() + L"\r\n");
        societyLog.imbue(std::locale::classic());
        societyLog
            << "frame,world_seconds,npc_id,job,intent,x,y,hp,max_hp,wealth,goods,insight,raid_weight,hostility,ending,event_count\n";
        if (!societyLog)
        {
            WriteLog(L"[Society] Cannot create NPC snapshot log.\r\n");
        }
    }
    if (profileLog.is_open())
    {
        profileLog.imbue(std::locale::classic());
        profileLog << std::fixed << std::setprecision(4);
        profileLog
            << "frame,frame_ms,fps,cpu_draw_swap_ms,previous_log_ms,draw_calls,world,post,ui,instances,triangles,instance_bytes,max_batch,material_breaks,capacity_breaks,explicit_flushes,immediate_flushes,text_hits,text_misses,text_evictions,mesh_creates,batching,console_log,post_enabled,bloom,edge_blur,panel,player_x,player_y,active_chunks,debug_overlay,seed,window_width,window_height,character_art,exposure,shadow,update_ms,monitor_ms,update_steps,submit_ms,swap_ms,chapter_stage,chapter_route,resident_queries_last_step,resident_candidates_last_step,gpu_sample_frame,gpu_shadow_ms,gpu_world_ms,gpu_post_ms\n";
        std::ofstream metadata(logDirectory / (sessionName + L".txt"));
        metadata << "schema=4\nimplementation=world3d-instanced-v1\nbuild=" << __DATE__ << ' ' << __TIME__
                 << "\nwindow_backend=GLFW\nglfw_version=" << glfwGetVersionString()
                 << "\nswap_interval=" << options.swapInterval << "\nperformance_mode=" << options.performanceMode << "\ntarget_fps=120\nframe_poll_ms=" << (hiddenTest && !pacedTest ? 0 : 6) << "\nfixed_step_hz=60\nseed=" << game.seed
                 << "\ntimer_period_1ms=" << highResolutionTimer << "\nmesh_cache=" << renderer->meshCacheStatus
                 << "\nstartup_mesh_creates=" << renderer->Stats().meshCreates << "\nGL_VENDOR=" << glGetString(GL_VENDOR)
                 << "\nGL_RENDERER=" << glGetString(GL_RENDERER) << "\nGL_VERSION=" << glGetString(GL_VERSION) << "\n";
        metadata.flush();
        profileLog.flush();
        WriteLog(profileLog && metadata
                     ? L"[Profile] CSV: " + profilePath.wstring() + L"\r\n"
                     : L"[Profile] Cannot create profiling files. Check Logs directory permissions.\r\n");
    }
    WriteLog(
        L"[MeshCache] " + std::wstring(renderer->meshCacheStatus.begin(), renderer->meshCacheStatus.end()) + L"\r\n");
    WriteLog(L"[Startup] Load character art.\r\n");
    sceneContext.heroineSprite = renderer->LoadSprite(directory / L"Assets" / L"heroine.png");
    const auto ui = directory / L"Assets" / L"UI";
    const wchar_t* headlines[] = {L"배달되지 않은 편지", L"끝나지 않는 새벽", L"반송된 편지", L"동쪽 우편 상점",
        L"야간 우편 신호", L"수신인 정정 장부", L"등가교환", L"남겨진 기억", L"사망의 책", L"두 이름의 복원",
        L"배달 완료", L"전승", L"꿈의 문지기 격파", L"저장된 세계로 돌아갈까요?", L"이번 삶을 마칠까요?",
        L"여행의 기록", L"주민 수첩"};
    for (int i = 0; i < static_cast<int>(std::size(headlines)); ++i)
        sceneContext.printedTitles.emplace(headlines[i], renderer->LoadSprite(ui /
            (std::wstring(i < 10 ? L"press-0" : L"press-") + std::to_wstring(i) + L".png")));
    sceneContext.counter = renderer->LoadSprite(ui / L"counter.png");
    sceneContext.relay = renderer->LoadSprite(ui / L"relay.png");
    sceneContext.arrival = renderer->LoadSprite(ui / L"arrival.png");
    sceneContext.archive = renderer->LoadSprite(ui / L"archive.png");
    sceneContext.signal = renderer->LoadSprite(ui / L"signal.png");
    sceneContext.evade = renderer->LoadSprite(ui / L"evade.png");
    sceneContext.reticle = renderer->LoadSprite(ui / L"reticle.png");
    sceneContext.logbook = renderer->LoadSprite(ui / L"logbook.png");
    sceneContext.memoryBook = renderer->LoadSprite(ui / L"book.png");
    WriteLog(L"[Startup] World uses cached 3D meshes; loading UI portraits only.\r\n");
    const wchar_t* residentFiles[] = {
        L"resident-hunter.png", L"resident-raider.png", L"resident-merchant.png", L"resident-seeker.png"};
    bool residentsReady = true;
    for (size_t i = 0; i < sceneContext.residentSprites.size(); ++i)
    {
        sceneContext.residentSprites[i] = renderer->LoadSprite(directory / L"Assets" / residentFiles[i]);
        residentsReady = residentsReady && sceneContext.residentSprites[i].texture;
    }
    if (!renderer->PostReady() || !sceneContext.heroineSprite.texture || !residentsReady)
    {
        sceneContext.showPostSettings = true;
        game.Notice(L"일부 그래픽 리소스가 준비되지 않았어. F6 상태와 콘솔 로그, Shaders / Assets 폴더를 확인해줘.");
    }
    sceneContext.renderer = renderer.get();
    scene = std::make_unique<GameScene>(sceneContext);
    WriteLog(L"[Startup] Scene ready.\r\n");
    if (hiddenTest)
    {
        bool pass = false;
        try { pass = GameAudio::Open(directory / L"Assets" / L"Audio", true) && HiddenPlaytest(qaDirectory, pacedTest); }
        catch (const std::exception& ex) { std::cerr << "Hidden playtest failed: " << ex.what() << std::endl; }
        Close();
        return pass ? 0 : 1;
    }
    GameAudio::Open(directory / L"Assets" / L"Audio");
    {
        DWORD value = 1, bytes = sizeof(value);
        if (RegGetValueW(HKEY_CURRENT_USER, DisplaySettingsKey, L"ScreenShake", RRF_RT_REG_DWORD, nullptr, &value, &bytes)
            == ERROR_SUCCESS)
            sceneContext.screenShake = value != 0;
    }
    GameAudio::Update(game, glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE);
    glfwSetKeyCallback(window, Keyboard);
    glfwSetFramebufferSizeCallback(window, Resize);
    glfwSetWindowFocusCallback(window, Focus);
    glfwSetWindowIconifyCallback(window, Iconify);
    lastTime = std::chrono::steady_clock::now();
    auto nextTick = lastTime;
    WriteLog(L"Save: " + game.savePath.wstring()
             + L"\r\nF5 save / F9 load. Controls and dialogue are shown in the game.\r\n");
    glfwPollEvents();
    while (!glfwWindowShouldClose(window))
    {
        const auto frameStart = std::chrono::steady_clock::now();
        if (frameStart >= nextTick)
        {
            Tick();
            const bool drawable = !glfwGetWindowAttrib(window, GLFW_ICONIFIED) && windowWidth > 0 && windowHeight > 0;
            nextTick = NextFrame(nextTick, frameStart, drawable);
            if (drawable)
            {
                Display();
            }
        }
        WaitForFrame(nextTick);
    }
    Close();
    return 0;
}
