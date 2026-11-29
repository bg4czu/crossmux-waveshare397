#pragma once

#include <Memory.h>

#include <cstdint>

class HalFile;

// Stop the audio worker before destroying this object or its borrowed HalFile.
class MusicMp3 {
 public:
  MusicMp3() = default;
  ~MusicMp3();
  MusicMp3(const MusicMp3&) = delete;
  MusicMp3& operator=(const MusicMp3&) = delete;
  bool begin(HalFile& file);
  bool sample(int16_t& value);
  bool failed() const;
  uint32_t rate() const;
  uint16_t channels() const;
  uint64_t totalFrames() const;

 private:
  struct State;
  memory::ByteBuffer storage;
  State* state = nullptr;
};
