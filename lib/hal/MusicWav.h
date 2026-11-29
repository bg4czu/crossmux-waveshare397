#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace MusicWav {
struct Info {
  uint32_t rate = 0;
  uint32_t offset = 0;
  uint32_t bytes = 0;
  uint16_t channels = 0;
};
inline uint16_t le16(const uint8_t* p) { return uint16_t(p[0]) | uint16_t(p[1]) << 8; }
inline uint32_t le32(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
// Bounded RIFF walker, shared with host tests. Reader exposes size/seek/read.
template <typename Reader>
bool parse(Reader& file, Info& result) {
  result = {};
  uint8_t header[24];
  const uint64_t size = file.size();
  if (size < 12 || !file.seek(0) || file.read(header, 12) != 12 || memcmp(header, "RIFF", 4) ||
      memcmp(header + 8, "WAVE", 4))
    return false;
  const uint64_t end = uint64_t(le32(header + 4)) + 8;
  if (end > size || end < 12) return false;
  bool format = false;
  for (uint64_t pos = 12; pos + 8 <= end;) {
    if (!file.seek(size_t(pos)) || file.read(header, 8) != 8) return false;
    const uint32_t len = le32(header + 4);
    const uint64_t data = pos + 8;
    if (len > end - data) return false;
    if (!memcmp(header, "fmt ", 4)) {
      if (len < 16 || file.read(header, 16) != 16 || le16(header) != 1 || le16(header + 14) != 16) return false;
      result.channels = le16(header + 2);
      result.rate = le32(header + 4);
      if ((result.channels != 1 && result.channels != 2) || result.rate < 8000 || result.rate > 48000 ||
          le16(header + 12) != result.channels * 2 || le32(header + 8) != result.rate * result.channels * 2)
        return false;
      format = true;
    } else if (!memcmp(header, "data", 4)) {
      if (!format || !len || len % (result.channels * 2) || data > UINT32_MAX) return false;
      result.offset = uint32_t(data);
      result.bytes = len;
      return true;
    }
    pos = data + len + (len & 1u);
  }
  return false;
}
}  // namespace MusicWav
