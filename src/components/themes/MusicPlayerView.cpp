#include "BaseTheme.h"
#if FREEINK_DEVICE_WAVESHARE_EPAPER_397
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "components/UITheme.h"

void BaseTheme::drawMusicPlayer(const GfxRenderer& r, const Rect rect, const char* title, const bool playing,
                                const uint8_t volume, const uint32_t elapsed, const uint32_t duration,
                                const bool error) const {
  const int line = r.getLineHeight(UI_12_FONT_ID);
  const int gap = 12, cx = rect.x + rect.width / 2;
  const int art = std::max(36, std::min(rect.width * 2 / 3, rect.height / 3));
  const int ay = rect.y + gap;
  r.drawRect(cx - art / 2, ay, art, art, 2, true);
  // A crisp monochrome musical note instead of a permanently animated cover.
  const int nx = cx - art / 10, ny = ay + art / 4, stem = art / 3;
  r.fillRect(nx, ny, 4, stem);
  r.fillRect(nx - art / 10, ny + stem - 5, art / 10 + 4, 10);
  r.drawLine(nx, ny, nx + art / 5, ny + art / 8, 4, true);
  int y = ay + art + gap;
  UITheme::drawCenteredWrappedText(r, Rect{rect.x, y, rect.width, line * 2 + 4}, UI_12_FONT_ID, title, 2, true,
                                   EpdFontFamily::BOLD);
  y += line * 2 + gap;
  char status[64];
  snprintf(status, sizeof(status), "%s   %s %u%%",
           error     ? tr(STR_MUSIC_ERROR)
           : playing ? tr(STR_MUSIC_PLAYING)
                     : tr(STR_MUSIC_PAUSED),
           tr(STR_MUSIC_VOLUME), volume);
  UITheme::drawCenteredText(r, rect, UI_10_FONT_ID, y, status);
  y += line + gap;
  y = drawProgressBar(r, Rect{rect.x + gap, y, rect.width - gap * 2, 8}, duration ? elapsed : 0,
                      std::max(uint32_t(1), duration), false);
  char timing[40];
  snprintf(timing, sizeof(timing), "%lu:%02lu / %lu:%02lu", (unsigned long)(elapsed / 60),
           (unsigned long)(elapsed % 60), (unsigned long)(duration / 60), (unsigned long)(duration % 60));
  if (!duration)
    snprintf(timing, sizeof(timing), "%lu:%02lu / --:--", (unsigned long)(elapsed / 60), (unsigned long)(elapsed % 60));
  UITheme::drawCenteredText(r, rect, UI_10_FONT_ID, y + 4, timing);
  const int bottom = rect.y + rect.height - line - gap;
  const int radius = std::min(rect.width / 4, (bottom - y - line - gap * 2) / 2);
  if (radius > 28) {
    const int cy = bottom - radius - gap;
    const auto circle = [&](int rad) {
      int px = cx + rad, py = cy;
      for (int n = 1; n <= 96; ++n) {
        const float a = n * 6.283185307f / 96;
        const int x = cx + int(rad * cosf(a)), yy = cy + int(rad * sinf(a));
        r.drawLine(px, py, x, yy);
        px = x;
        py = yy;
      }
    };
    circle(radius);
    circle(radius / 3);
    UITheme::drawCenteredText(r, Rect{cx - radius, cy - radius + 8, radius * 2, line}, UI_10_FONT_ID, cy - radius + 8,
                              tr(STR_MUSIC_LIBRARY));
    r.drawText(UI_12_FONT_ID, cx - radius + 14, cy - line / 2, "|<<");
    r.drawText(UI_12_FONT_ID, cx + radius - 55, cy - line / 2, ">>|");
    r.drawText(UI_12_FONT_ID, cx - 8, cy - line / 2, playing ? "||" : ">");
    r.drawText(UI_10_FONT_ID, cx - 10, cy + radius - line - 8, ">||");
  }
  UITheme::drawCenteredText(r, rect, UI_10_FONT_ID, bottom, tr(STR_MUSIC_HINT));
}
#endif
