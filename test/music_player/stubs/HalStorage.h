#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
extern std::vector<uint8_t> fixture;
class HalFile {
  size_t pos = 0;

 public:
  size_t size() { return fixture.size(); }
  size_t position() const { return pos; }
  bool seek(size_t p) {
    if (p > size()) return false;
    pos = p;
    return true;
  }
  int read(void* dst, size_t count) {
    if (count > size() - pos) count = size() - pos;
    memcpy(dst, fixture.data() + pos, count);
    pos += count;
    return int(count);
  }
  operator bool() const { return true; }
};
struct TestStorage {
  HalFile open(const char*) { return {}; }
};
extern TestStorage Storage;
