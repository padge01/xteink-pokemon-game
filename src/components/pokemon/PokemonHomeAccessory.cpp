#if defined(CROSSINK_ENABLE_POKEMON)

#include "PokemonHomeAccessory.h"

#include <I18n.h>
#include <Memory.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"
#include "PokemonArt.h"
#include "fontIds.h"

namespace pokemon {
namespace {

template <size_t Size>
const char* fitText(const GfxRenderer& renderer, int font, const char* source, int width, char (&out)[Size],
                    EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  std::snprintf(out, Size, "%s", source ? source : "");
  int length = utf8SafeTruncateBuffer(out, static_cast<int>(std::strlen(out)));
  out[length] = '\0';
  while (length > 0 && renderer.getTextWidth(font, out, style) > width) {
    length = utf8SafeTruncateBuffer(out, length - 1);
    out[length] = '\0';
  }
  return out;
}

}  // namespace

bool pokemonHomeAccessorySupported(const uint8_t theme) {
  const auto selected = static_cast<CrossPointSettings::UI_THEME>(theme);
  return selected == CrossPointSettings::UI_THEME::DASHBOARD || selected == CrossPointSettings::UI_THEME::LYRA ||
         selected == CrossPointSettings::UI_THEME::LYRA_3_COVERS ||
         selected == CrossPointSettings::UI_THEME::ROUNDEDRAFF;
}

void drawPokemonHomeAccessory(const GfxRenderer& renderer, const PokemonHooks::HomeSnapshot& snap, const Rect bounds) {
  if (!snap.speciesId || bounds.width < 220 || bounds.height < 54) return;

  constexpr int kPadX = 18;
  renderer.fillRect(bounds.x, bounds.y, bounds.width, bounds.height, false);
  renderer.drawLine(bounds.x + kPadX, bounds.y + 1, bounds.x + bounds.width - kPadX, bounds.y + 1, true);

  // Keep PokemonArt (256-byte palette + scanlines) off the Home render stack.
  const int spriteBox = std::min(60, bounds.height - 8);
  const Rect spriteRect{bounds.x + kPadX, bounds.y + (bounds.height - spriteBox) / 2 + 1, spriteBox, spriteBox};
  if (auto art = makeUniqueNoThrow<PokemonArt>()) {
    art->thumbnail(renderer, snap.speciesId, spriteRect);
  }

  // Optional far-right pending badge pill when encounters/gyms/choices await.
  int rightEdge = bounds.x + bounds.width - kPadX;
  if (snap.pendingCount > 0) {
    char badge[12];
    std::snprintf(badge, sizeof(badge), "%u", static_cast<unsigned>(snap.pendingCount));
    const int bw = std::max(28, renderer.getTextWidth(UI_10_FONT_ID, badge, EpdFontFamily::BOLD) + 14);
    const int bh = 26;
    const int bx = rightEdge - bw;
    const int by = bounds.y + (bounds.height - bh) / 2 + 1;
    renderer.fillRoundedRect(bx, by, bw, bh, 13, Color::Black);
    const int tw = renderer.getTextWidth(UI_10_FONT_ID, badge, EpdFontFamily::BOLD);
    const int th = renderer.getLineHeight(UI_10_FONT_ID);
    renderer.drawText(UI_10_FONT_ID, bx + (bw - tw) / 2, by + (bh - th) / 2, badge, false, EpdFontFamily::BOLD);
    rightEdge = bx - 12;
  }

  // Right stats column: Level + Dex on top; Route progress or Badges on bottom.
  char rightTop[28], rightBottom[28];
  std::snprintf(rightTop, sizeof(rightTop), "Lv %u · %u/151", static_cast<unsigned>(snap.level),
                static_cast<unsigned>(snap.caught));
  if (snap.stepsToNext > 0) {
    std::snprintf(rightBottom, sizeof(rightBottom), "%u/%um", static_cast<unsigned>(snap.steps),
                  static_cast<unsigned>(snap.stepsToNext));
  } else {
    std::snprintf(rightBottom, sizeof(rightBottom), "%u/8 Badges", static_cast<unsigned>(snap.badges));
  }
  const int rtW = renderer.getTextWidth(UI_10_FONT_ID, rightTop, EpdFontFamily::BOLD);
  const int rbW = renderer.getTextWidth(UI_10_FONT_ID, rightBottom, EpdFontFamily::REGULAR);
  const int rightColW = std::max(rtW, rbW);

  const int leftX = spriteRect.x + spriteRect.width + 12;
  const int leftMaxW = std::max(40, rightEdge - rightColW - 14 - leftX);

  const int h12 = renderer.getLineHeight(UI_12_FONT_ID);
  const int h10 = renderer.getLineHeight(UI_10_FONT_ID);
  const int barSpace = snap.stepsToNext > 0 ? 7 : 0;
  const int topY = bounds.y + std::max(4, (bounds.height - (h12 + h10 + 3 + barSpace)) / 2);
  const int botY = topY + h12 + 3;

  char nameFit[40], areaFit[32];
  renderer.drawText(UI_12_FONT_ID, leftX, topY,
                    fitText(renderer, UI_12_FONT_ID, snap.displayName, leftMaxW, nameFit, EpdFontFamily::BOLD), true,
                    EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID, leftX, botY,
                    fitText(renderer, UI_10_FONT_ID, snap.areaName, leftMaxW, areaFit, EpdFontFamily::REGULAR), true,
                    EpdFontFamily::REGULAR);

  renderer.drawText(UI_10_FONT_ID, rightEdge - rtW, topY + (h12 - h10) / 2, rightTop, true, EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID, rightEdge - rbW, botY, rightBottom, true, EpdFontFamily::REGULAR);

  // Subtle 4px route progress bar under the right column while walking a route.
  if (snap.stepsToNext > 0 && rightColW >= 40) {
    const int barY = botY + h10 + 2;
    if (barY + 4 <= bounds.y + bounds.height - 1) {
      const int barX = rightEdge - rightColW;
      renderer.drawRect(barX, barY, rightColW, 4, true);
      const int fillW =
          std::min(rightColW, static_cast<int>((static_cast<uint32_t>(snap.steps) * rightColW) / snap.stepsToNext));
      if (fillW > 0) renderer.fillRect(barX, barY, fillW, 4, true);
    }
  }
}

}  // namespace pokemon

#endif
