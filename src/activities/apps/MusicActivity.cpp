#include "MusicActivity.h"
#if FREEINK_DEVICE_WAVESHARE_EPAPER_397
#include <HalMusicPlayer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <SoundFeedback.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "components/SubpageLayout.h"
#include "components/UITheme.h"

void MusicActivity::onEnter() {
  Activity::onEnter();
  savedOrientation = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  SoundFeedback::setSuspended(true);
  tracks = makeUniqueNoThrow<Library>();
  if (!tracks) {
    LOG_ERR("MUSIC", "OOM: library");
    error = true;
    requestUpdate();
    return;
  }
  snprintf((*tracks)[0].data(), (*tracks)[0].size(), "%s", tr(STR_MUSIC_TEST));
  count = 1;
  Storage.ensureDirectoryExists("/music");
  auto dir = Storage.open("/music");
  for (int scanned = 0; dir && scanned < 512 && count < int(tracks->size()); ++scanned) {
    auto entry = dir.openNextFile();
    if (!entry) break;
    if (entry.isDirectory()) continue;
    auto& name = (*tracks)[count];
    const size_t len = entry.getName(name.data(), name.size());
    if (len < 4 || len >= name.size() - 1) continue;
    const char* ext = strrchr(name.data(), '.');
    if (!ext || (strcasecmp(ext, ".wav") && strcasecmp(ext, ".mp3") && strcasecmp(ext, ".flac"))) continue;
    ++count;
  }
  std::sort(tracks->begin() + 1, tracks->begin() + count,
            [](const auto& a, const auto& b) { return strcmp(a.data(), b.data()) < 0; });
  confirmHeld = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  requestUpdate();
}

void MusicActivity::onExit() {
  HalMusicPlayer::close();
  powerLock.reset();
  SoundFeedback::setSuspended(false);
  tracks.reset();
  renderer.setOrientation(savedOrientation);
  Activity::onExit();
}

void MusicActivity::play(const int index) {
  if (!tracks || index < 0 || index >= count) return;
  HalMusicPlayer::close();
  playing = false;
  if (!powerLock) powerLock = makeUniqueNoThrow<HalPowerManager::Lock>();
  if (!powerLock) {
    LOG_ERR("MUSIC", "OOM: power lock");
    error = true;
    return;
  }
  char path[200];
  snprintf(path, sizeof(path), "/music/%s", (*tracks)[index].data());
  current = selected = index;
  playing = index == 0 ? HalMusicPlayer::openTest(volume) : HalMusicPlayer::open(path, volume);
  error = !playing;
  if (error) powerLock.reset();
  list = false;
  lastPaint = millis();
  requestUpdate();
}

void MusicActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back) && list) {
    activityManager.goToApps();
    return;
  }
  RenderLock lock(*this);
  if (playing && !HalMusicPlayer::isPlaying()) {
    playing = false;
    if (HalMusicPlayer::failed() || !HalMusicPlayer::atEnd()) {
      error = true;
      powerLock.reset();
      requestUpdate();
    } else if (current + 1 < count)
      play(current + 1);
    else {
      powerLock.reset();
      requestUpdate();
    }
  }
  if (mappedInput.wasReleased(Button::Back)) {
    list = true;
    requestUpdate();
    return;
  }
  if (mappedInput.wasPressed(Button::Confirm)) {
    confirmAt = millis();
    confirmHeld = false;
  }
  if (!list && mappedInput.isPressed(Button::Confirm) && !confirmHeld && millis() - confirmAt >= 700) {
    confirmHeld = true;
    list = true;
    requestUpdate();
  }
  if (mappedInput.wasReleased(Button::Confirm)) {
    if (confirmHeld) {
      confirmHeld = false;
      return;
    }
    if (list)
      play(selected);
    else if (playing) {
      HalMusicPlayer::pause();
      playing = false;
      powerLock.reset();
    } else if (current >= 0) {
      // At EOF start the track again; otherwise preserve decoder/file position.
      if (HalMusicPlayer::atEnd() || error)
        play(current);
      else {
        powerLock = makeUniqueNoThrow<HalPowerManager::Lock>();
        playing = powerLock && HalMusicPlayer::resume(volume);
        error = !playing;
        if (!playing) powerLock.reset();
      }
    }
    requestUpdate();
  }
  const int direction = mappedInput.wasReleased(Button::Right) ? 1 : mappedInput.wasReleased(Button::Left) ? -1 : 0;
  if (direction && count) {
    if (list)
      selected = (selected + direction + count) % count;
    else
      play((current + direction + count) % count);
    requestUpdate();
  }
  const int volumeStep = mappedInput.wasReleased(Button::Up) ? 5 : mappedInput.wasReleased(Button::Down) ? -5 : 0;
  if (volumeStep) {
    volume = uint8_t(std::clamp(int(volume) + volumeStep, 0, 100));
    HalMusicPlayer::setVolume(volume);
    requestUpdate();
  }
  // E-paper progress refreshes at five-second intervals, without animation.
  if (!list && playing && millis() - lastPaint >= 5000) {
    lastPaint = millis();
    requestUpdate();
  }
}

void MusicActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true);
  GUI.drawHeader(renderer, SubpageLayout::headerRect(safe, metrics), tr(STR_MUSIC_TITLE));
  const auto body = SubpageLayout::insetHorizontal(SubpageLayout::contentRect(safe, metrics), 16);
  if (!count) {
    UITheme::drawCenteredWrappedText(renderer, body, UI_12_FONT_ID, tr(STR_MUSIC_EMPTY), 4);
  } else if (list) {
    GUI.drawList(renderer, body, count, selected, [this](int i) { return std::string((*tracks)[i].data()); }, nullptr);
  } else {
    GUI.drawMusicPlayer(renderer, body, (*tracks)[current].data(), playing, volume, HalMusicPlayer::elapsedSeconds(),
                        HalMusicPlayer::durationSeconds(), error);
  }
  const auto labels = mappedInput.mapLabels(list ? tr(STR_BACK) : tr(STR_MUSIC_LIBRARY),
                                            list      ? tr(STR_MUSIC_PLAY)
                                            : playing ? tr(STR_MUSIC_PAUSE)
                                                      : tr(STR_MUSIC_PLAY),
                                            tr(STR_MUSIC_PREVIOUS), tr(STR_MUSIC_NEXT));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
#endif
