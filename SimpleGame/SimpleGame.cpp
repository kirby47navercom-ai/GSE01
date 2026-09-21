/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software under the What The Hell License.
This program is distributed WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Renderer.h"
#include "Game.h"
#include "GameScene.h"
#include "Dependencies/freeglut.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <windows.h>

namespace
{
    std::unique_ptr<Renderer> renderer;
    Game game;
    SceneContext sceneContext{game};
    std::unique_ptr<GameScene> scene;
    bool closing = false;
    int windowId = 0;
    HWND nativeWindow = nullptr;
    auto lastTime = std::chrono::steady_clock::now();
    double accumulator = 0;

    bool OpenLogConsole()
    {
        if (!GetConsoleWindow() && !AllocConsole())
        {
            MessageBoxW(nullptr, L"로그 콘솔을 생성하지 못했어.", L"PROJECT 13", MB_OK | MB_ICONWARNING);
            return false;
        }
        FILE* output = nullptr;
        FILE* errors = nullptr;
        const errno_t outputResult = freopen_s(&output, "CONOUT$", "w", stdout);
        const errno_t errorResult = freopen_s(&errors, "CONOUT$", "w", stderr);
        if (outputResult || errorResult)
        {
            MessageBoxW(nullptr, L"콘솔 출력 스트림을 연결하지 못했어.", L"PROJECT 13", MB_OK | MB_ICONWARNING);
            return false;
        }
        std::cout.clear();
        std::wcout.clear();
        std::cerr.clear();
        std::wcerr.clear();
        SetConsoleTitleW(L"PROJECT 13 | Render profiling");
        ShowWindow(GetConsoleWindow(), SW_SHOW);
        std::wcout << L"[Render] Console ready. Per-frame draw calls and FPS follow.\n" << std::flush;
        return true;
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
        static uint64_t frameNumber = 0;
        const double interval = std::chrono::duration<double>(start - previous).count();
        previous = start;
        scene->Draw();
        glutSwapBuffers();
        // Include swap/vsync wait, but do not claim this is GPU execution time.
        if (interval > 0)
        {
            elapsed += interval;
            renderElapsed += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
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
        // Log every completed frame, including UI/post draws. Avoid forced per-line flushing.
        const auto& stats = renderer->Stats();
        std::wcout << L"[Render] frame=" << ++frameNumber << L" draw_calls=" << stats.DrawCalls() << L" world="
                   << stats.worldCalls << L" post=" << stats.postCalls << L" ui=" << stats.uiCalls << L" fps="
                   << (interval > 0 ? std::to_wstring(1.0 / interval) : L"N/A") << L'\n';
    }

    void Timer(int)
    {
        if (closing)
        {
            return;
        }
        if (nativeWindow && GetForegroundWindow() != nativeWindow && game.panel == Panel::None)
        {
            game.ClearInput();
            game.panel = Panel::Pause;
        }
        const auto now = std::chrono::steady_clock::now();
        accumulator += (std::min)(.1, std::chrono::duration<double>(now - lastTime).count());
        lastTime = now;
        while (accumulator >= 1.0 / 60)
        {
            scene->Update(1.f / 60);
            accumulator -= 1.0 / 60;
        }
        glutPostRedisplay();
        glutTimerFunc(8, Timer, 0);
    }

    void KeyDown(unsigned char key, int, int)
    {
        if (renderer && (key == '[' || key == ']'))
        {
            renderer->post.exposure = std::clamp(renderer->post.exposure + (key == ']' ? .1f : -.1f), .25f, 3.f);
            sceneContext.showPostSettings = true;
            return;
        }
        game.Press(key);
    }

    void KeyUp(unsigned char key, int, int)
    {
        game.Release(key);
    }

    void Special(int key, int, int)
    {
        if (renderer)
        {
            auto& post = renderer->post;
            if (key == GLUT_KEY_F1)
            {
                post.enabled = !post.enabled;
            }
            if (key == GLUT_KEY_F2)
            {
                post.bloom = !post.bloom;
            }
            if (key == GLUT_KEY_F3)
            {
                post.vignette = !post.vignette;
            }
            if (key == GLUT_KEY_F4)
            {
                post.edgeBlur = !post.edgeBlur;
            }
            if (key == GLUT_KEY_F6)
            {
                sceneContext.showPostSettings = !sceneContext.showPostSettings;
            }
            if (key == GLUT_KEY_F7)
            {
                sceneContext.useCharacterArt = !sceneContext.useCharacterArt;
            }
            if (key == GLUT_KEY_F8)
            {
                post = PostSettings{};
                sceneContext.useCharacterArt = true;
            }
            if (key == GLUT_KEY_F10)
            {
                sceneContext.showDebugStats = !sceneContext.showDebugStats;
            }
            if ((key >= GLUT_KEY_F1 && key <= GLUT_KEY_F4) || key == GLUT_KEY_F7 || key == GLUT_KEY_F8)
            {
                sceneContext.showPostSettings = true;
            }
        }
        if (key == GLUT_KEY_F5)
        {
            game.Notice(game.Save(game.savePath) ? L"세계·유산·대화 기록 저장 완료"
                                                 : L"저장 실패 / 저장 경로와 디스크 공간을 확인하세요.");
        }
        if (key == GLUT_KEY_F9)
        {
            game.panel = Panel::ConfirmLoad;
            game.ClearInput();
        }
    }

    void Resize(int w, int h)
    {
        if (renderer)
        {
            renderer->Resize(w, h);
        }
    }

    void Visibility(int state)
    {
        if (state != GLUT_VISIBLE)
        {
            game.ClearInput();
            game.panel = Panel::Pause;
        }
    }

    void Close()
    {
        closing = true;
        scene.reset();
        sceneContext.renderer = nullptr;
        // Release GPU resources while the window's context still exists.
        renderer.reset();
    }
}

int main(int argc, char** argv)
{
    if (argc > 1 && std::string(argv[1]) == "--scene-self-test")
    {
        return RunSceneGraphTests();
    }
    if (argc > 1 && std::string(argv[1]) == "--self-test")
    {
        const int sceneResult = RunSceneGraphTests();
        return sceneResult ? sceneResult : RunSelfTests();
    }
    const bool bloomSelfTest = argc > 1 && std::string(argv[1]) == "--bloom-self-test";
    const bool meshSelfTest = argc > 1 && std::string(argv[1]) == "--mesh-self-test";
    // Keep self-test stdout available for command-line redirection and automation.
    if (!bloomSelfTest && !meshSelfTest)
    {
        OpenLogConsole();
    }
    const auto now = static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    game = Game(static_cast<uint32_t>(now ^ (now >> 32)));
    wchar_t executable[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768)
    {
        std::cerr << "Cannot locate executable directory.\n";
        return 1;
    }
    const auto directory = std::filesystem::path(executable).parent_path();
    game.savePath = directory / L"Saves" / L"level1-v2.txt";

    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(1280, 720);
    windowId = glutCreateWindow("PROJECT 13 | Last Light | Playable Prototype");
    if (windowId <= 0)
    {
        return 1;
    }
    nativeWindow = WindowFromDC(wglGetCurrentDC());
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glewExperimental = GL_TRUE;
    const GLenum status = glewInit();
    if (status != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 required. " << glewGetErrorString(status) << "\n";
        glutDestroyWindow(windowId);
        return 1;
    }
    while (glGetError() != GL_NO_ERROR)
    {
    }
    renderer = std::make_unique<Renderer>(directory / L"Shaders");
    if (!renderer->IsInitialized())
    {
        MessageBoxW(nullptr,
            L"렌더러 초기화 실패. 실행 파일 옆 Shaders 폴더와 콘솔 로그를 확인해주세요.",
            L"PROJECT 13",
            MB_OK | MB_ICONERROR);
        renderer.reset();
        glutDestroyWindow(windowId);
        return 1;
    }
    renderer->Resize(1280, 720);
    if (bloomSelfTest || meshSelfTest)
    {
        const bool passed = meshSelfTest ? renderer->CheckMeshes() : renderer->CheckBloom();
        renderer.reset();
        glutDestroyWindow(windowId);
        return passed ? 0 : 1;
    }
    sceneContext.heroineSprite = renderer->LoadSprite(directory / L"Assets" / L"heroine.png");
    if (!renderer->PostReady() || !sceneContext.heroineSprite.texture)
    {
        sceneContext.showPostSettings = true;
        game.Notice(L"일부 그래픽 리소스가 준비되지 않았어. F6 상태와 콘솔 로그, Shaders / Assets 폴더를 확인해줘.");
    }
    sceneContext.renderer = renderer.get();
    scene = std::make_unique<GameScene>(sceneContext);
    glutIgnoreKeyRepeat(1);
    glutDisplayFunc(Display);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(Special);
    glutVisibilityFunc(Visibility);
    glutCloseFunc(Close);
    lastTime = std::chrono::steady_clock::now();
    glutTimerFunc(8, Timer, 0);
    std::wcout << L"Save: " << game.savePath.wstring()
               << L"\nF5 save / F9 load. Controls and dialogue are shown in the game.\n";
    glutMainLoop();
    scene.reset();
    sceneContext.renderer = nullptr;
    renderer.reset();
    return 0;
}
