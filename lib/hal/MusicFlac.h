#pragma once

#include <Memory.h>

#include <cstdint>

class HalFile;

// The audio worker must be stopped before destroying the borrowed file/decoder.
class MusicFlac {
 public:
  MusicFlac() = default;
  ~MusicFlac();
  MusicFlac(const MusicFlac&) = delete;
  MusicFlac& operator=(const MusicFlac&) = delete;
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
