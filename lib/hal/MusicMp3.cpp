#include "MusicMp3.h"

#if FREEINK_DEVICE_WAVESHARE_EPAPER_397
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <new>

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#define DR_MP3_NO_SIMD
#define DR_MP3_ONLY_MP3
#define DRMP3_DATA_CHUNK_SIZE 16384
#include "vendor/dr_mp3.h"

struct MusicMp3::State {
  drmp3 decoder{};
  // Transform scratch lives in decoder, not on the 8 KiB audio task stack.
  // One fixed internal-RAM block avoids heap growth/fragmentation while decoding.
  uint8_t compressed[DRMP3_DATA_CHUNK_SIZE];
  int16_t pcm[256 * 2];
  HalFile* file = nullptr;
  size_t available = 0, cursor = 0;
  uint64_t length = 0;
  bool claimed = false, initialized = false, error = false;

  static size_t read(void* context, void* dst, size_t size) {
    auto& s = *static_cast<State*>(context);
    size_t done = 0;
    while (done < size) {
      const size_t pos = s.file->position();
      if (pos >= s.file->size()) break;
      const size_t count = std::min(size - done, s.file->size() - pos);
      const int n = s.file->read(static_cast<uint8_t*>(dst) + done, count);
      if (n <= 0) {
        s.error = true;
        break;
      }
      done += size_t(n);
    }
    return done;
  }
  static drmp3_bool32 seek(void* context, const int offset, const drmp3_seek_origin origin) {
    auto& s = *static_cast<State*>(context);
    const int64_t base = origin == DRMP3_SEEK_SET ? 0 : origin == DRMP3_SEEK_CUR ? s.file->position() : s.file->size();
    const int64_t position = base + offset;
    if (position < 0 || uint64_t(position) > s.file->size()) return false;
    return s.file->seek(size_t(position));
  }
  static drmp3_bool32 tell(void* context, drmp3_int64* position) {
    *position = static_cast<State*>(context)->file->position();
    return true;
  }
  // C API allocation callbacks lend this pool and reclaim it without freeing
  // its backing storage. Reject growth; no allocator runs in the audio worker.
  static void* allocate(const size_t size, void* context) {
    auto& s = *static_cast<State*>(context);
    if (s.claimed || size > sizeof(s.compressed)) {
      s.error = true;
      return nullptr;
    }
    s.claimed = true;
    return s.compressed;
  }
  static void* reallocate(void* ptr, const size_t size, void* context) {
    auto& s = *static_cast<State*>(context);
    if (!ptr) return allocate(size, context);
    if (ptr != s.compressed || size > sizeof(s.compressed)) {
      s.error = true;
      return nullptr;
    }
    return ptr;
  }
  static void release(void* ptr, void* context) {
    auto& s = *static_cast<State*>(context);
    if (ptr == s.compressed) s.claimed = false;
  }
};

MusicMp3::~MusicMp3() {
  if (!state) return;
  if (state->initialized) drmp3_uninit(&state->decoder);
  state->~State();
}

bool MusicMp3::begin(HalFile& file) {
  static_assert(sizeof(State) <= 64 * 1024, "MP3 state must fit the reviewed internal-RAM budget");
  if (state || !file || !file.seek(0)) return false;
  storage = memory::makeInternalByteBufferNoThrow(sizeof(State));
  if (!storage) {
    LOG_ERR("MUSIC", "OOM: MP3 decoder (%u bytes internal)", unsigned(sizeof(State)));
    return false;
  }
  state = ::new (storage.get()) State{};
  state->file = &file;
  const drmp3_allocation_callbacks allocation{state, State::allocate, State::reallocate, State::release};
  state->initialized = drmp3_init(&state->decoder, State::read, State::seek, State::tell, nullptr, state, &allocation);
  if (!state->initialized || state->error || (channels() != 1 && channels() != 2) || rate() < 8000 || rate() > 48000) {
    return false;
  }
  // Use Xing/Info/VBRI count without scanning the entire song. Untagged streams
  // keep unknown duration until EOF, so opening a long song cannot stall the UI.
  if (state->decoder.totalPCMFrameCount != DRMP3_UINT64_MAX) {
    state->length = drmp3_get_pcm_frame_count(&state->decoder);
  }
  LOG_INF("MUSIC", "MP3 decoder: %u bytes internal, %lu Hz, %u ch", unsigned(sizeof(State)), (unsigned long)rate(),
          channels());
  return true;
}

bool MusicMp3::sample(int16_t& value) {
  if (!state || !state->initialized || state->error) return false;
  auto& s = *state;
  if (s.cursor == s.available) {
    s.available = size_t(drmp3_read_pcm_frames_s16(&s.decoder, 256, s.pcm));
    s.cursor = 0;
    if (s.error || s.decoder.mp3FrameSampleRate != rate() || s.decoder.mp3FrameChannels != channels()) {
      s.error = true;
      return false;
    }
    if (!s.available) return false;
  }
  const size_t offset = s.cursor++ * channels();
  int32_t mono = s.pcm[offset];
  if (channels() == 2) mono = (mono + s.pcm[offset + 1]) / 2;
  value = int16_t(mono);
  return true;
}
bool MusicMp3::failed() const { return state && state->error; }
uint32_t MusicMp3::rate() const { return state ? state->decoder.sampleRate : 0; }
uint16_t MusicMp3::channels() const { return state ? uint16_t(state->decoder.channels) : 0; }
uint64_t MusicMp3::totalFrames() const { return state ? state->length : 0; }
#endif
