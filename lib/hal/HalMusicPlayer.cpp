#include "HalMusicPlayer.h"

#if FREEINK_DEVICE_WAVESHARE_EPAPER_397
#include <HalAudioOutput.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#if defined(ARDUINO_ARCH_ESP32)
#include <freertos/task.h>
#endif

#include "MusicFlac.h"
#include "MusicMp3.h"
#include "MusicWav.h"

namespace HalMusicPlayer {
namespace {
// One bounded allocation (~1 KiB) only while the player is open. File state and
// resampler are off the audio task's small stack; never buffer a complete song.
struct Session {
  HalFile file;
  MusicWav::Info info;
  std::unique_ptr<MusicMp3> mp3;
  std::unique_ptr<MusicFlac> flac;
  uint8_t buffer[512];
  size_t buffered = 0, cursor = 0;
  uint32_t remaining = 0, phase = 0;
  int16_t left = 0, right = 0;
  bool primed = false;
  bool testTune = false;
  bool stackReported = false;
  std::atomic<uint32_t> outputLimit{0};
  uint64_t inputFrames = 0, expectedInputFrames = 0;
  std::atomic<uint32_t> frames{0};
  std::atomic<bool> error{false};

  bool sample(int16_t& out) {
    if (mp3 || flac) {
      if (mp3 ? mp3->sample(out) : flac->sample(out)) {
        ++inputFrames;
        return true;
      }
      if ((mp3 ? mp3->failed() : flac->failed()) || (expectedInputFrames && inputFrames < expectedInputFrames))
        error = true;
      outputLimit = uint32_t(std::min(uint64_t(UINT32_MAX - 1), (inputFrames * 16000 + info.rate - 1) / info.rate));
      return false;
    }
    const size_t frameBytes = info.channels * 2;
    if (cursor == buffered) {
      const size_t count = std::min(size_t(remaining), sizeof(buffer));
      if (!count) return false;
      const int n = file.read(buffer, count);
      if (n <= 0 || size_t(n) % frameBytes) {
        error = true;
        return false;
      }
      buffered = size_t(n);
      cursor = 0;
      remaining -= uint32_t(n);
    }
    int32_t sum = int16_t(MusicWav::le16(buffer + cursor));
    if (info.channels == 2) sum = (sum + int16_t(MusicWav::le16(buffer + cursor + 2))) / 2;
    out = int16_t(sum);
    cursor += frameBytes;
    return true;
  }
};
std::unique_ptr<Session> session;

int readPcm(uint8_t* dst, const size_t bytes) {
  auto& s = *session;
  const uint32_t alreadyProduced = s.frames.load();
  if (alreadyProduced >= s.outputLimit || s.error) return s.error ? -1 : 0;
  size_t produced = 0;
  if (s.testTune) {
    constexpr float notes[] = {261.63f, 329.63f, 392.0f, 523.25f, 440.0f, 349.23f, 293.66f, 392.0f};
    while (produced + 2 <= bytes && alreadyProduced + produced / 2 < s.outputLimit) {
      const uint32_t frame = alreadyProduced + produced / 2;
      const uint32_t noteFrame = frame % 8000;
      const float t = noteFrame / 16000.0f;
      const float envelope = std::min(1.0f, t / 0.02f) * std::max(0.0f, 1.0f - t / 0.48f);
      const float phase = 6.283185307f * notes[(frame / 8000) % 8] * t;
      const int16_t value = int16_t(4500 * envelope * (sinf(phase) + 0.2f * sinf(2 * phase)));
      dst[produced++] = uint8_t(value);
      dst[produced++] = uint8_t(uint16_t(value) >> 8);
    }
    s.frames.fetch_add(produced / 2);
    return int(produced);
  }
  if (!s.primed) {
    if (!s.sample(s.left)) return s.error ? -1 : 0;
    if (!s.sample(s.right)) s.right = s.left;
    s.primed = true;
  }
  // Linear resampling into the board's fixed 16 kHz mono output. Position is
  // retained across callbacks/pause; no float, per-sample I/O or allocations.
  while (produced + 2 <= bytes && alreadyProduced + produced / 2 < s.outputLimit) {
    while (s.phase >= 16000) {
      s.phase -= 16000;
      s.left = s.right;
      if (!s.sample(s.right) && s.error) {
        s.frames.fetch_add(produced / 2);
        return produced ? int(produced) : s.error ? -1 : 0;
      }
    }
    if (alreadyProduced + produced / 2 >= s.outputLimit) break;
    const int16_t value = int16_t(int32_t(s.left) + (int32_t(s.right) - s.left) * int32_t(s.phase) / 16000);
    dst[produced++] = uint8_t(value);
    dst[produced++] = uint8_t(uint16_t(value) >> 8);
    s.phase += s.info.rate;
  }
  s.frames.fetch_add(produced / 2);
#if defined(ARDUINO_ARCH_ESP32)
  if ((s.mp3 || s.flac) && !s.stackReported && s.frames.load() >= 16000) {
    s.stackReported = true;
    LOG_INF("MUSIC", "Decoder audio task stack headroom: %u", unsigned(uxTaskGetStackHighWaterMark(nullptr)));
  }
#endif
  return int(produced);
}
}  // namespace

bool open(const char* path, const uint8_t volume) {
  close();
  session = makeUniqueNoThrow<Session>();
  if (!session) {
    LOG_ERR("MUSIC", "OOM: session");
    return false;
  }
  auto& s = *session;
  s.file = Storage.open(path);
  const char* extension = strrchr(path, '.');
  if (extension && !strcasecmp(extension, ".flac")) {
    s.flac = makeUniqueNoThrow<MusicFlac>();
    if (!s.flac || !s.flac->begin(s.file)) {
      if (!s.flac) LOG_ERR("MUSIC", "OOM: FLAC wrapper");
      close();
      return false;
    }
    s.info.rate = s.flac->rate();
    s.info.channels = s.flac->channels();
    s.expectedInputFrames = s.flac->totalFrames();
  } else if (extension && !strcasecmp(extension, ".mp3")) {
    s.mp3 = makeUniqueNoThrow<MusicMp3>();
    if (!s.mp3) {
      LOG_ERR("MUSIC", "OOM: MP3 wrapper");
      close();
      return false;
    }
    if (!s.mp3->begin(s.file)) {
      close();
      return false;
    }
    s.info.rate = s.mp3->rate();
    s.info.channels = s.mp3->channels();
    s.expectedInputFrames = s.mp3->totalFrames();
  }
  if (s.mp3 || s.flac) {
    s.outputLimit = s.expectedInputFrames
                        ? uint32_t(std::min(uint64_t(UINT32_MAX - 1),
                                            (s.expectedInputFrames * 16000 + s.info.rate - 1) / s.info.rate))
                        : UINT32_MAX;
    if (resume(volume)) return true;
    close();
    return false;
  }
  if (!s.file || !MusicWav::parse(s.file, s.info) || !s.file.seek(s.info.offset)) {
    close();
    return false;
  }
  s.remaining = s.info.bytes;
  const uint64_t inputFrames = s.info.bytes / (s.info.channels * 2);
  s.outputLimit = uint32_t((inputFrames * 16000 + s.info.rate - 1) / s.info.rate);
  LOG_INF("MUSIC", "WAV %lu Hz, %u ch, %lu bytes", (unsigned long)s.info.rate, s.info.channels,
          (unsigned long)s.info.bytes);
  if (resume(volume)) return true;
  close();
  return false;
}
bool resume(const uint8_t volume) { return session && HalAudioOutput::playPcm(readPcm, nullptr, 16000, 1, volume); }
bool openTest(const uint8_t volume) {
  close();
  session = makeUniqueNoThrow<Session>();
  if (!session) {
    LOG_ERR("MUSIC", "OOM: test session");
    return false;
  }
  session->testTune = true;
  session->info.rate = 16000;
  session->info.channels = 1;
  session->info.bytes = 16 * 16000 * 2;
  session->outputLimit = 16 * 16000;
  LOG_INF("MUSIC", "Built-in speaker test, 16 seconds");
  if (resume(volume)) return true;
  close();
  return false;
}
void pause() { HalAudioOutput::shutdown(); }
void close() {
  // shutdown joins the SDK worker before its captured source can be released.
  pause();
  session.reset();
}
bool isPlaying() { return session && HalAudioOutput::isPlaying(); }
bool failed() { return session && session->error.load(); }
bool atEnd() { return session && session->frames.load() >= session->outputLimit; }
uint32_t elapsedSeconds() { return session ? session->frames.load() / 16000 : 0; }
uint32_t durationSeconds() {
  if (!session) return 0;
  const uint32_t limit = session->outputLimit.load();
  return limit == UINT32_MAX ? 0 : limit / 16000;
}
void setVolume(const uint8_t volume) { HalAudioOutput::setVolume(volume); }
}  // namespace HalMusicPlayer
#endif
