#pragma once
#include "Game.h"
#include "Renderer.h"
#include <chrono>
#include <fstream>

class Monitoring
{
public:
    void Open(const std::filesystem::path& logs, const std::wstring& session);
    bool Publish(const Game& game,
        const RenderStats& stats,
        uint64_t frame,
        double frameMs,
        double drawMs,
        double renderAgeMs,
        bool focused);
    void Close();

private:
    std::filesystem::path snapshot;
    std::ofstream events;
    std::string sessionId;
    uint64_t lastEvent = 0, sequence = 0;
    double previousWriteMs = 0;
    std::chrono::steady_clock::time_point next{};
};
