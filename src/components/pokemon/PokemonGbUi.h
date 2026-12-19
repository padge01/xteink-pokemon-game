#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "MappedInputManager.h"
#include "PokemonArt.h"
#include "PokemonArtPath.h"

namespace pokemon {
enum class Align { Left, Center, Right };

// One set of SD tiles and scanlines per adventure, shared by its child activities.
class PokemonGbUi {
  GfxRenderer& r;
  MappedInputManager* input;
  uint8_t glyphs[56 * 16]{}, border[8 * 6]{};
  bool font = false, frame = false;
  int padding = 0, footerY = 0, headerY = 0;
  void tile(int x, int y, const uint8_t* bits, int stride, int scale, bool black = true);

 public:
  explicit PokemonGbUi(GfxRenderer& renderer, MappedInputManager* mapped = nullptr) : r(renderer), input(mapped) {}
  PokemonArt art{};
  int w = 0, h = 0;
  void load();
  void header(const char* title);
  void footer(const char* confirm = nullptr, bool cycle = false);
  void text(int x, int y, const char* value, int scale = 2, Align align = Align::Left, int limit = 0,
            bool black = true);
  void textTight(int x, int y, const char* value, int scale = 2, Align align = Align::Left, int limit = 0);
  void center(int y, const char* value, int scale = 2) { text(w / 2, y, value, scale, Align::Center, w - 40); }
  void cursor(int x, int y, bool down = false);
  void box(Rect rect, const char* label = nullptr);
  int dialogue(int height, const char* label, bool more = true);
  void bar(int x, int y, int width, int height, int value, int total);
  void hp(int x, int y, int right, int value, int total);
  void bracket(int x, int y, int width, bool player);
};
}  // namespace pokemon
#endif
