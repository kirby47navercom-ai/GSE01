#pragma once
#include <filesystem>

class Game;

namespace GameAudio
{
    void Open(const std::filesystem::path& directory);
    void Update(const Game& game, bool focused);
    enum class Channel { Music, Effects };
    int Volume(Channel channel);
    void CycleVolume(Channel channel);
    void Close();
}
