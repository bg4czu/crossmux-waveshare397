#pragma once
#include <cstddef>
#include <cstdint>
namespace HalAudioOutput {
using ReadCallback = int (*)(uint8_t*, size_t);
using SeekCallback = bool (*)(size_t);
bool playPcm(ReadCallback, SeekCallback, uint32_t, uint8_t, uint8_t);
void shutdown();
bool isPlaying();
void setVolume(uint8_t);
}  // namespace HalAudioOutput
