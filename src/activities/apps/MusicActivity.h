#pragma once
#if FREEINK_DEVICE_WAVESHARE_EPAPER_397
#include <HalPowerManager.h>

#include <array>

#include "activities/Activity.h"

class MusicActivity final : public Activity {
 public:
  MusicActivity(GfxRenderer& renderer, MappedInputManager& input) : Activity("Music", renderer, input) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return playing; }

 private:
  // Filenames are bounded. A single fallible ~12 KiB library allocation avoids
  // unbounded std::vector/string growth and is released when leaving the app.
  using Library = std::array<std::array<char, 192>, 64>;
  std::unique_ptr<Library> tracks;
  std::unique_ptr<HalPowerManager::Lock> powerLock;
  int count = 0, selected = 0, current = -1;
  uint8_t volume = 90;
  bool playing = false, list = true, error = false, confirmHeld = false;
  unsigned long confirmAt = 0, lastPaint = 0;
  GfxRenderer::Orientation savedOrientation;
  void play(int index);
};
#endif
