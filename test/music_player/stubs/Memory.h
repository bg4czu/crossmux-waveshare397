#pragma once
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
namespace memory {
extern bool failInternal;
extern bool failPsram;
extern int internalAllocations;
struct FreeDeleter {
  void operator()(uint8_t* ptr) const {
    if (ptr) --internalAllocations;
    std::free(ptr);
  }
};
using ByteBuffer = std::unique_ptr<uint8_t, FreeDeleter>;
inline ByteBuffer makeInternalByteBufferNoThrow(size_t size) {
  if (failInternal) return {};
  auto* ptr = static_cast<uint8_t*>(std::calloc(1, size));
  if (ptr) ++internalAllocations;
  return ByteBuffer{ptr};
}
inline bool psramHasHeadroom(size_t, size_t, size_t) { return !failPsram; }
inline ByteBuffer makePsramByteBufferNoThrow(size_t size) {
  if (failPsram) return {};
  return makeInternalByteBufferNoThrow(size);
}
}  // namespace memory
template <typename T>
std::unique_ptr<T> makeUniqueNoThrow() {
  return std::unique_ptr<T>(new (std::nothrow) T());
}
