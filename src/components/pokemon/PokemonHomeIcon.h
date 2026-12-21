#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include <Icon.h>

#include <array>

namespace pokemon {
// A small line symbol for the launcher, including when the SD pack is absent.
inline constexpr auto homeBits = [] {
  std::array<uint8_t, 24 * 3> bits{};
  for (int y = 0; y < 24; ++y) {
    for (int x = 0; x < 24; ++x) {
      const int dx = 2 * x - 23, dy = 2 * y - 23;
      const int r2 = dx * dx + dy * dy;
      const bool ink = (r2 >= 324 && r2 <= 484) || (r2 >= 25 && r2 <= 81) || (dy * dy == 1 && r2 >= 81 && r2 < 324);
      if (!ink) bits[y * 3 + x / 8] |= 128 >> (x % 8);
    }
  }
  return bits;
}();
inline constexpr freeink::Icon homeIcon{24, 24, 12, homeBits.data()};
}  // namespace pokemon
#endif
