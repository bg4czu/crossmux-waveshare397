#include "MusicFlac.h"

#if FREEINK_DEVICE_WAVESHARE_EPAPER_397
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <new>

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_SIMD
#include "vendor/dr_flac.h"

struct MusicFlac::State {
  // Only native FLAC is opened. dr_flac allocates its decoder and maximum frame
  // scratch together at open. Keep that block in PSRAM, not the audio task stack
  // or scarce internal heap. Reject extra/growing allocations and huge seektables.
  static constexpr size_t MAX_DECODER_BYTES = 768 * 1024;
  memory::ByteBuffer decoderStorage;
  drflac* decoder = nullptr;
  HalFile* file = nullptr;
  int16_t pcm[256 * 2];
  size_t available = 0, cursor = 0, allocated = 0;
  bool error = false;

  static size_t read(void* context, void* dst, size_t size) {
    auto& s = *static_cast<State*>(context);
    size_t done = 0;
    while (done < size) {
      const size_t pos = s.file->position();
      if (pos >= s.file->size()) break;
      const int n = s.file->read(static_cast<uint8_t*>(dst) + done, std::min(size - done, s.file->size() - pos));
      if (n <= 0) {
        s.error = true;
        break;
      }
      done += size_t(n);
    }
    return done;
  }
  static drflac_bool32 seek(void* context, int offset, drflac_seek_origin origin) {
    auto& s = *static_cast<State*>(context);
    const int64_t base = origin == DRFLAC_SEEK_SET   ? 0
                         : origin == DRFLAC_SEEK_CUR ? s.file->position()
                                                     : s.file->size();
    const int64_t position = base + offset;
    return position >= 0 && uint64_t(position) <= s.file->size() && s.file->seek(size_t(position));
  }
  static drflac_bool32 tell(void* context, drflac_int64* position) {
    *position = static_cast<State*>(context)->file->position();
    return true;
  }
  static void* allocate(size_t size, void* context) {
    auto& s = *static_cast<State*>(context);
    if (s.decoderStorage || !size || size > MAX_DECODER_BYTES || !memory::psramHasHeadroom(size, size, 64 * 1024)) {
      s.error = true;
      return nullptr;
    }
    s.decoderStorage = memory::makePsramByteBufferNoThrow(size);
    if (!s.decoderStorage) {
      s.error = true;
      LOG_ERR("MUSIC", "OOM: FLAC decoder (%u bytes PSRAM)", unsigned(size));
      return nullptr;
    }
    s.allocated = size;
    return s.decoderStorage.get();
  }
  static void* reallocate(void* ptr, size_t size, void* context) {
    auto& s = *static_cast<State*>(context);
    if (!ptr) return allocate(size, context);
    if (ptr == s.decoderStorage.get() && size <= s.allocated) return ptr;
    s.error = true;
    return nullptr;
  }
  static void release(void* ptr, void* context) {
    auto& s = *static_cast<State*>(context);
    if (ptr == s.decoderStorage.get()) s.decoderStorage.reset();
  }
};

MusicFlac::~MusicFlac() {
  if (!state) return;
  if (state->decoder) drflac_close(state->decoder);
  state->~State();
}

bool MusicFlac::begin(HalFile& file) {
  if (state || !file || !file.seek(0)) return false;
  // Validate STREAMINFO before allowing the C library to size its scratch.
  uint8_t header[42];
  if (file.read(header, sizeof(header)) != sizeof(header) || memcmp(header, "fLaC", 4) || (header[4] & 0x7f) ||
      header[5] || header[6] || header[7] != 34)
    return false;
  const uint32_t sampleRate = (uint32_t(header[18]) << 12) | (uint32_t(header[19]) << 4) | (header[20] >> 4);
  const unsigned ch = ((header[20] >> 1) & 7) + 1;
  const unsigned bits = ((header[20] & 1) << 4) + (header[21] >> 4) + 1;
  if (sampleRate < 8000 || sampleRate > 96000 || ch > 2 || bits < 8 || bits > 24 || !file.seek(0)) return false;
  static_assert(sizeof(State) < 2048, "FLAC wrapper internal-RAM budget");
  storage = memory::makeInternalByteBufferNoThrow(sizeof(State));
  if (!storage) {
    LOG_ERR("MUSIC", "OOM: FLAC wrapper");
    return false;
  }
  state = ::new (storage.get()) State{};
  state->file = &file;
  const drflac_allocation_callbacks allocation{state, State::allocate, State::reallocate, State::release};
  state->decoder = drflac_open(State::read, State::seek, State::tell, state, &allocation);
  if (!state->decoder || state->error) return false;
  LOG_INF("MUSIC", "FLAC decoder: %u bytes PSRAM, %lu Hz, %u ch, %u bits", unsigned(state->allocated),
          (unsigned long)rate(), channels(), bits);
  return true;
}

bool MusicFlac::sample(int16_t& value) {
  if (!state || !state->decoder || state->error) return false;
  auto& s = *state;
  if (s.cursor == s.available) {
    s.available = size_t(drflac_read_pcm_frames_s16(s.decoder, 256, s.pcm));
    s.cursor = 0;
    if (s.error || !s.available) return false;
  }
  const size_t offset = s.cursor++ * channels();
  int32_t mono = s.pcm[offset];
  if (channels() == 2) mono = (mono + s.pcm[offset + 1]) / 2;
  value = int16_t(mono);
  return true;
}
bool MusicFlac::failed() const { return state && state->error; }
uint32_t MusicFlac::rate() const { return state && state->decoder ? state->decoder->sampleRate : 0; }
uint16_t MusicFlac::channels() const { return state && state->decoder ? state->decoder->channels : 0; }
uint64_t MusicFlac::totalFrames() const { return state && state->decoder ? state->decoder->totalPCMFrameCount : 0; }
#endif
