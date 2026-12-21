#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonGbUi.h"

#include <GfxRenderer.h>
#include <HalPowerManager.h>
#include <I18n.h>
#include <Utf8.h>

#include <algorithm>
#include <cstring>

#include "fontIds.h"

namespace pokemon {
namespace {
constexpr int GLYPH_FEMALE = 100;
constexpr int GLYPH_MALE = 101;
static const uint8_t EXTRA_GLYPHS[2][8] = {
    // ♀ (U+2640) — 7x7 classic 1-bit pixel symbol inside 8x8 tile
    {0x38, 0x44, 0x44, 0x38, 0x10, 0x7C, 0x10, 0x00},
    // ♂ (U+2642) — 7x7 classic 1-bit pixel symbol inside 8x8 tile
    {0x1E, 0x06, 0x0A, 0x70, 0x88, 0x88, 0x70, 0x00},
};

int glyph(uint32_t c) {
  if (c >= 32 && c <= 126) return c - 32;
  switch (c) {
    case U'é':
    case U'É':
      return 95;
    case U'▶':
      return 96;
    case U'▼':
      return 97;
    case U'·':
      return 98;
    case U'→':
      return 99;
    case U'♀':
      return GLYPH_FEMALE;
    case U'♂':
      return GLYPH_MALE;
    case U'’':
    case U'‘':
      return '\'' - 32;
    case U'–':
    case U'—':
      return '-' - 32;
    default:
      return -1;
  }
}
}  // namespace
void PokemonGbUi::load() {
  w = r.getScreenWidth();
  h = r.getScreenHeight();
  int t, right, b, left;
  r.getOrientedViewableTRBL(&t, &right, &b, &left);
  padding = std::max({24, left, right});
  headerY = std::max(15, t);
  footerY = h - 41 - std::max(16, b);
  font = art.tiles(pokemonUiArtPath(UiArt::Font), glyphs, 16, 7);
  frame = art.tiles(pokemonUiArtPath(UiArt::Frame), border, 6, 1);
}

void PokemonGbUi::tile(int x, int y, const uint8_t* bits, int stride, int scale, bool black) {
  for (int row = 0; row < 8; ++row)
    for (int col = 0; col < 8; ++col)
      if (bits[row * stride] & (128 >> col)) r.fillRect(x + col * scale, y + row * scale, scale, scale, black);
}

void PokemonGbUi::text(int x, int y, const char* value, int scale, Align align, int limit, bool black) {
  if (!value || !*value) return;
  if (!limit) limit = w - 16 - x;
  const auto* start = reinterpret_cast<const unsigned char*>(value);
  const auto* p = start;
  int cells = 0, spaces = 0;
  bool bitmap = font;
  while (bitmap && *p) {
    const int i = glyph(utf8NextCodepoint(&p));
    if (i < 0) {
      bitmap = false;
      break;
    }
    if (i < GLYPH_FEMALE) {
      bool blank = true;
      for (int j = 0; j < 8; ++j)
        if (glyphs[(i / 16 * 8 + j) * 16 + i % 16]) blank = false;
      if (blank && i) bitmap = false;
    }
    ++cells;
    if (!i) ++spaces;
  }
  while (scale > 2 && cells * 8 * scale > limit) --scale;
  const int squeeze = cells * 8 * scale > limit ? 4 * scale : 0;
  const int width = cells * 8 * scale - spaces * squeeze;
  const auto aligned = [&](int size) {
    return x - (align == Align::Center ? size / 2 : align == Align::Right ? size : 0);
  };
  if (!bitmap || width > limit) {
    const int id = scale > 2 ? UI_12_FONT_ID : UI_10_FONT_ID;
    const auto style = scale > 2 ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    // Nicknames can contain 32 bytes of arbitrary keyboard input. Keep the
    // fitted prefix on a UTF-8 boundary without allocating a temporary string.
    char prefix[64];
    int length = r.getTextWidth(id, value, style);
    if (length > limit) {
      size_t end = std::min(strlen(value), sizeof(prefix) - 1);
      memcpy(prefix, value, end);
      do {
        do {
          --end;
        } while (end && (static_cast<unsigned char>(prefix[end]) & 0xc0) == 0x80);
        prefix[end] = 0;
        length = r.getTextWidth(id, prefix, style);
      } while (end && length > limit);
      value = prefix;
    }
    const auto bounds = r.getTextVerticalBounds(id, value, style);
    r.drawText(id, aligned(length), y + 4 * scale - (bounds.top + bounds.bottom) / 2, value, black, style);
    return;
  }
  x = aligned(width);
  p = start;
  while (*p) {
    const int i = glyph(utf8NextCodepoint(&p));
    if (i >= GLYPH_FEMALE) {
      tile(x, y, EXTRA_GLYPHS[i - GLYPH_FEMALE], 1, scale, black);
    } else {
      tile(x, y, glyphs + i / 16 * 128 + i % 16, 16, scale, black);
    }
    x += 8 * scale - (i ? 0 : squeeze);
  }
}
void PokemonGbUi::textTight(int x, int y, const char* value, int scale, Align align, int limit) {
  if (!value || !*value) return;
  if (!font) {
    text(x, y, value, scale, align, limit);
    return;
  }
  const auto* start = reinterpret_cast<const unsigned char*>(value);
  const auto* p = start;
  int cells = 0;
  while (*p) {
    const int i = glyph(utf8NextCodepoint(&p));
    if (i < 0) {
      text(x, y, value, scale, align, limit);
      return;
    }
    ++cells;
  }
  const int adv = 7 * scale;
  const int width = cells * adv;
  if (limit > 0 && width > limit) {
    text(x, y, value, scale, align, limit);
    return;
  }
  int dx = x - (align == Align::Center ? width / 2 : align == Align::Right ? width : 0);
  p = start;
  while (*p) {
    const int i = glyph(utf8NextCodepoint(&p));
    if (i >= GLYPH_FEMALE) {
      tile(dx, y, EXTRA_GLYPHS[i - GLYPH_FEMALE], 1, scale, true);
    } else {
      tile(dx, y, glyphs + i / 16 * 128 + i % 16, 16, scale, true);
    }
    dx += adv;
  }
}
void PokemonGbUi::cursor(int x, int y, bool down) {
  if (font) {
    const int index = down ? 97 : 96;
    tile(x, y, glyphs + index / 16 * 128 + index % 16, 16, 2);
  } else {
    for (int i = 0; i < 7; ++i) {
      if (down)
        r.fillRect(x + 1 + i, y + 4 + i, 14 - 2 * i, 1);
      else
        r.fillRect(x + 4 + i, y + 1 + i, 1, 14 - 2 * i);
    }
  }
}
void PokemonGbUi::header(const char* title) {
  const int x = w - padding - 40;
  text(padding, headerY + 2, title, 2, Align::Left, x - padding - 10);
  r.drawRect(x, headerY, 36, 18, 2, true);
  r.fillRect(x + 36, headerY + 5, 4, 8);
  const int count = std::min(4, (int(powerManager.getBatteryPercentage()) + 24) / 25);
  for (int i = 0; i < count; ++i) r.fillRect(x + 4 + i * 7, headerY + 4, 5, 10);
}
void PokemonGbUi::footer(const char* confirm, bool cycle) {
  if (!input) return;  // Sleep cards have no controls.
  const auto labels =
      input->mapLabels(tr(STR_BACK), confirm, cycle ? tr(STR_POKEMON_PREV) : "", cycle ? tr(STR_POKEMON_NEXT) : "");
  const char* buttons[] = {labels.btn1, labels.btn2, labels.btn3, labels.btn4};
  const int width = (w - 2 * padding - 24) / 4;
  for (int i = 0; i < 4; ++i) {
    if (!buttons[i] || !*buttons[i]) continue;
    const int x = padding + i * (width + 8);
    const bool active = buttons[i] == confirm;
    if (active)
      r.fillRect(x, footerY, width, 41);
    else
      r.drawRect(x, footerY, width, 41, 2, true);
    text(x + width / 2, footerY + 13, buttons[i], 2, Align::Center, width - 6, !active);
  }
}

void PokemonGbUi::box(Rect a, const char* label) {
  if (frame && !(a.width % 16) && !(a.height % 16)) {
    for (int x = 0; x < a.width; x += 16) {
      const int i = x == 0 ? 0 : x == a.width - 16 ? 2 : 1;
      tile(a.x + x, a.y, border + i, 6, 2);
      tile(a.x + x, a.y + a.height - 16, border + (i == 1 ? 1 : i + 3), 6, 2);
    }
    for (int y = 16; y < a.height - 16; y += 16) {
      tile(a.x, a.y + y, border + 4, 6, 2);
      tile(a.x + a.width - 16, a.y + y, border + 4, 6, 2);
    }
  } else {
    for (int d : {4, 9}) r.drawRect(a.x + d, a.y + d, a.width - 2 * d, a.height - 2 * d, 2, true);
  }
  if (label) {
    const int width = font ? 16 * strlen(label) : r.getTextWidth(UI_10_FONT_ID, label);
    r.fillRect(a.x + 28, a.y, width, 16, false);
    text(a.x + 28, a.y, label);
  }
}
int PokemonGbUi::dialogue(int height, const char* label, bool more) {
  const int top = footerY - 15 - height;
  box(Rect{16, top, w - 32, height}, label);
  if (more) cursor(w - 62, top + height - 32, true);
  return top;
}
void PokemonGbUi::bar(int x, int y, int width, int height, int value, int total) {
  r.drawRect(x, y, width, height, 2, true);
  if (total > 0 && value > 0)
    r.fillRect(x + 4, y + 4, std::max(1, (width - 8) * std::min(value, total) / total), height - 8);
}
void PokemonGbUi::hp(int x, int y, int right, int value, int total) {
  text(x, y, tr(STR_POKEMON_HP));
  bar(x + 40, y - 1, right - x - 40, 16, value, total);
}
void PokemonGbUi::bracket(int x, int y, int width, bool player) {
  r.fillRect(player ? x + width - 4 : x, y - 33, 4, 36);
  r.fillRect(x, y, width, 3);
  for (int i = 0; i < 4; ++i) r.fillRect(player ? x + 2 * i : x + width - 2 * i - 2, y - 2 * i, 2, 2 * i + 3);
}
}  // namespace pokemon
#endif
