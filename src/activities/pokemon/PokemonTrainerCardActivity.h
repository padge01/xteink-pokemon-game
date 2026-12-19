#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"

namespace pokemon {
class PokemonTrainerCardActivity final : public PokemonScreen {
  int count() const override { return 0; }
  void choose() override { finish(); }
  void paint() override;
  void drawBadgeFallback(int index, int x, int y);

 public:
  PokemonTrainerCardActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonTrainerCard", r, input, u, s) {}
};
}  // namespace pokemon
#endif
