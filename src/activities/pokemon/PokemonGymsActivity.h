#pragma once
#if defined(CROSSINK_ENABLE_POKEMON)
#include "PokemonScreen.h"
namespace pokemon {
class PokemonGymsActivity final : public PokemonScreen {
  int count() const override { return GYM_COUNT; }
  int next() const;
  bool canFight(int gym) const;
  const char* destination(int gym) const;
  void choose() override;
  void paint() override;

 public:
  PokemonGymsActivity(GfxRenderer& r, MappedInputManager& input, PokemonGbUi& u, const PokemonState& s)
      : PokemonScreen("PokemonGyms", r, input, u, s) {
    selected = next() - 1;
  }
};
}  // namespace pokemon
#endif
