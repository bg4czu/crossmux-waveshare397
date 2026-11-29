#pragma once
#include <cstdint>

namespace HalMusicPlayer {
bool open(const char* path, uint8_t volume);
bool openTest(uint8_t volume);
bool resume(uint8_t volume);
void pause();
void close();
bool isPlaying();
bool failed();
bool atEnd();
uint32_t elapsedSeconds();
uint32_t durationSeconds();
void setVolume(uint8_t volume);
}  // namespace HalMusicPlayer
