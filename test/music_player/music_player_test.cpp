#include <HalAudioOutput.h>
#include <HalStorage.h>

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#include "../../lib/hal/HalMusicPlayer.h"
#include "../../lib/hal/MusicWav.h"

std::vector<uint8_t> fixture;
TestStorage Storage;
namespace memory {
bool failInternal = false;
bool failPsram = false;
int internalAllocations = 0;
}  // namespace memory
static HalAudioOutput::ReadCallback reader;
static bool active = false;
namespace HalAudioOutput {
bool playPcm(ReadCallback callback, SeekCallback, uint32_t rate, uint8_t ch, uint8_t) {
  assert(rate == 16000 && ch == 1);
  reader = callback;
  active = true;
  return true;
}
void shutdown() {
  active = false;
  reader = nullptr;
}
bool isPlaying() { return active; }
void setVolume(uint8_t) {}
}  // namespace HalAudioOutput
static void append16(uint16_t n) {
  fixture.push_back(n);
  fixture.push_back(n >> 8);
}
static void append32(uint32_t n) {
  append16(n);
  append16(n >> 16);
}
static void tag(const char* p) {
  for (int i = 0; i < 4; ++i) fixture.push_back(p[i]);
}
static void wav(uint32_t rate, uint16_t channels, bool junk = false) {
  fixture.clear();
  tag("RIFF");
  append32(36 + rate * channels * 2 + (junk ? 10 : 0));
  tag("WAVE");
  if (junk) {
    tag("JUNK");
    append32(1);
    append16(0);
  }
  tag("fmt ");
  append32(16);
  append16(1);
  append16(channels);
  append32(rate);
  append32(rate * channels * 2);
  append16(channels * 2);
  append16(16);
  tag("data");
  append32(rate * channels * 2);
  for (uint32_t i = 0; i < rate; ++i) {
    append16(int16_t(i % 1000 - 500));
    if (channels == 2) append16(int16_t(500 - i % 1000));
  }
}
static int pump(std::vector<uint8_t>& output) {
  uint8_t buffer[512];
  const int n = reader(buffer, sizeof(buffer));
  if (n > 0) output.insert(output.end(), buffer, buffer + n);
  return n;
}
static std::vector<uint8_t> drain() {
  std::vector<uint8_t> output;
  for (int i = 0; i < 20000; ++i) {
    if (pump(output) <= 0) return output;
  }
  assert(false && "EOF did not terminate");
  return output;
}
int main(int argc, char** argv) {
  MusicWav::Info info;
  HalFile file;
  for (const uint32_t rate : {8000u, 16000u, 22050u, 44100u, 48000u}) {
    for (const uint16_t ch : {1, 2}) {
      wav(rate, ch, true);
      assert(MusicWav::parse(file, info) && info.rate == rate && info.channels == ch);
      assert(HalMusicPlayer::open("/test.wav", 65));
      const auto complete = drain();
      assert(complete.size() == 32000 && HalMusicPlayer::atEnd());
      assert(reader(nullptr, 0) == 0);  // Repeated EOF must stay EOF.
      assert(HalMusicPlayer::elapsedSeconds() == 1 && HalMusicPlayer::durationSeconds() == 1);
      if (ch == 2)
        for (const auto byte : complete) assert(byte == 0);  // Stereo downmix cancels.
      HalMusicPlayer::close();
      assert(HalMusicPlayer::open("/test.wav", 65));
      std::vector<uint8_t> resumed;
      assert(pump(resumed) == 512);
      HalMusicPlayer::pause();
      assert(!HalMusicPlayer::isPlaying());
      assert(HalMusicPlayer::resume(65));
      const auto tail = drain();
      resumed.insert(resumed.end(), tail.begin(), tail.end());
      assert(resumed == complete);
      HalMusicPlayer::close();
    }
  }
  wav(16000, 1);
  fixture[34] = 24;
  assert(!MusicWav::parse(file, info));
  wav(16000, 1);
  fixture.resize(50);
  assert(!MusicWav::parse(file, info));
  wav(16000, 1);
  fixture[22] = 3;
  assert(!MusicWav::parse(file, info));
  wav(16000, 1);
  fixture[40] = 0xff;
  assert(!MusicWav::parse(file, info));
  wav(16000, 1);
  fixture[0] = 'X';
  assert(!MusicWav::parse(file, info));
  assert(HalMusicPlayer::openTest(65));
  std::vector<uint8_t> builtIn;
  for (int i = 0; i < 1002; ++i)
    if (pump(builtIn) <= 0) break;
  assert(builtIn.size() == 512000 && HalMusicPlayer::atEnd());
  assert(HalMusicPlayer::durationSeconds() == 16);
  HalMusicPlayer::close();
  puts("PASS: 10 WAV rate/channel combinations, padding, finite EOF, pause/resume and malformed inputs");
  for (int arg = 1; arg < argc; ++arg) {
    const std::string path(argv[arg]);
    const bool flac = path.size() >= 5 && path.substr(path.size() - 5) == ".flac";
    const char* testPath = flac ? "/test.flac" : "/test.mp3";
    std::ifstream input(argv[arg], std::ios::binary);
    assert(input);
    fixture.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    memory::failInternal = true;
    assert(!HalMusicPlayer::open(testPath, 65));
    assert(!HalMusicPlayer::isPlaying() && memory::internalAllocations == 0);
    memory::failInternal = false;
    if (flac) {
      memory::failPsram = true;
      assert(!HalMusicPlayer::open(testPath, 65));
      assert(!HalMusicPlayer::isPlaying() && memory::internalAllocations == 0);
      memory::failPsram = false;
    }
    assert(HalMusicPlayer::open(testPath, 65));
    const auto decoded = drain();
    assert(decoded.size() > 16000 && !HalMusicPlayer::failed() && HalMusicPlayer::atEnd());
    assert(reader(nullptr, 0) == 0);
    HalMusicPlayer::close();
    assert(memory::internalAllocations == 0);
    assert(HalMusicPlayer::open(testPath, 65));
    std::vector<uint8_t> resumed;
    for (int n = 0; n < 20; ++n) assert(pump(resumed) == 512);
    HalMusicPlayer::pause();
    assert(!HalMusicPlayer::isPlaying());
    assert(HalMusicPlayer::resume(65));
    const auto tail = drain();
    resumed.insert(resumed.end(), tail.begin(), tail.end());
    assert(resumed == decoded);
    HalMusicPlayer::close();
    assert(memory::internalAllocations == 0);
    std::ofstream output(std::string(argv[arg]) + ".decoded.pcm", std::ios::binary);
    output.write(reinterpret_cast<const char*>(decoded.data()), decoded.size());
    printf("PASS: decode, EOF, pause/resume, OOM, cleanup: %s (%u bytes)\n", argv[arg], unsigned(decoded.size()));
    if (flac) {
      if (path.find("tone-") != std::string::npos) assert(decoded.size() == 64000);
      const auto original = fixture;
      // Unknown STREAMINFO duration still terminates and produces identical PCM.
      fixture[21] &= 0xf0;
      for (size_t i = 22; i < 26; ++i) fixture[i] = 0;
      assert(HalMusicPlayer::open(testPath, 65));
      assert(HalMusicPlayer::durationSeconds() == 0);
      assert(drain() == decoded && !HalMusicPlayer::failed() && HalMusicPlayer::atEnd());
      HalMusicPlayer::close();
      fixture = original;
      // Corruption in encoded audio is caught by frame CRC/known-length EOF.
      fixture[fixture.size() - 10] ^= 0x55;
      if (HalMusicPlayer::open(testPath, 65)) {
        drain();
        assert(HalMusicPlayer::failed());
        HalMusicPlayer::close();
      }
      fixture = original;
      fixture.resize(fixture.size() / 2);
      if (HalMusicPlayer::open(testPath, 65)) {
        drain();
        assert(HalMusicPlayer::failed());
        HalMusicPlayer::close();
      }
      assert(memory::internalAllocations == 0);
      fixture = original;
      // A huge seektable must fail the bounded PSRAM allocation, without leaking.
      fixture.resize(42);
      fixture[4] = 0;
      fixture.push_back(0x83);
      const unsigned seekBytes = 18 * 50000;
      fixture.push_back(uint8_t(seekBytes >> 16));
      fixture.push_back(uint8_t(seekBytes >> 8));
      fixture.push_back(uint8_t(seekBytes));
      fixture.resize(46 + seekBytes, 0xff);
      assert(!HalMusicPlayer::open(testPath, 65));
      assert(memory::internalAllocations == 0);
      fixture = original;
      // STREAMINFO advertises unsupported multichannel audio: reject before allocation.
      fixture[20] = uint8_t((fixture[20] & 0xf1) | (5 << 1));
      assert(!HalMusicPlayer::open(testPath, 65));
      assert(memory::internalAllocations == 0);
      fixture = original;
    }
  }
  if (argc > 1) {
    fixture.resize(fixture.size() / 2);
    const std::string last(argv[argc - 1]);
    if (HalMusicPlayer::open(last.c_str(), 65)) {
      drain();
      assert(HalMusicPlayer::failed());
      HalMusicPlayer::close();
    }
    assert(memory::internalAllocations == 0);
  }
  fixture.assign(40000, 0x55);
  assert(!HalMusicPlayer::open("/invalid.mp3", 65));
  assert(!HalMusicPlayer::open("/invalid.flac", 65));
  assert(memory::internalAllocations == 0);
}
